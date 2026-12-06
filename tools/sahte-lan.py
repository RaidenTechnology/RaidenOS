#!/usr/bin/env python3
"""dhcpsahte senaryosunun sahte agi: yalnizca 127.0.0.1 uzerinde QEMU ile konusur.

QEMU'nun socket agi Ethernet cercevesini UDP paketi icinde verir. Burada DHCP sunucusu ve gecit
(192.168.50.1) ile DNS (192.168.50.9) taklit edilir. Istemcinin gormesi gereken sira:
  1. kesif : yalniz bozuk cevaplar, hicbiri kabul edilmemeli
  2. kesif : .10 teklifi, istege red
  3. kesif : .20 teklifi; ilk istek yanitsiz (ayni kimlikle yinelenmeli), sonra bozuk onaylar,
             gecerli onay (20 s) ve ardindan oyalayici red
  yenileme : ilk paket yanitsiz, tekrari onaylanir; sonraki yenileme cevapsiz kalir, kira biter
  sessizlik: bir sure hicbir kesife cevap yok
  sonraki  : .30 kirasi (20 s), yenilemesi reddedilir
  son      : .40 kirasi (3600 s), gecit ve DNS sacma

Sunucu istemciyi de denetler. Kurala uymayan (saglamasi bozuk, yayin biti yok, istek secenekleri
eksik) mesaj yanitsiz kalir. Tuzaklar: tekrar eden kesif kimligi, redden hemen sonra kesif ya da
kiranin yarisindan once yenileme .66 adresini getirir; teklif edilmeyen adres istenirse (bozuk bir
cevap kabul edilmis demektir) o adres onaylanir. Senaryo bunlarin hicbirini gormemeli.
"""
import socket
import struct
import time

QEMU = ("127.0.0.1", 18068)
BIZ = ("127.0.0.1", 18067)
OMUR_S = 400  # Betik olduremezse kendi biter.
SESSIZLIK_S = 20
RED_ARALIK_S = 0.5  # Istemci redden sonra 1 s bekler.
YENILEME_ALT_S = 8  # 20 s kiranin yarisi 10 s.

BIZIM_MAC = bytes((2, 0x11, 0x22, 0x33, 0x44, 0x55))
YAYIN_MAC = b"\xff" * 6
YAYIN_IP = b"\xff" * 4


def ip(a, b, c, d):
    return bytes((a, b, c, d))


GECIT = ip(192, 168, 50, 1)
DNS = ip(192, 168, 50, 9)
BASKA_SUNUCU = ip(192, 168, 50, 99)
KOTU = ip(192, 168, 50, 66)
SESSIZ = ip(192, 168, 50, 77)
MASKE = ip(255, 255, 255, 0)

TEKLIF, ONAY, RED = 2, 5, 6


def saglama(b):
    if len(b) % 2:
        b += b"\0"
    t = sum(struct.unpack(f">{len(b) // 2}H", b))
    while t > 0xFFFF:
        t = (t & 0xFFFF) + (t >> 16)
    return 0xFFFF - t


def cerceve(varis, tur, yuk):
    return varis + BIZIM_MAC + struct.pack(">H", tur) + yuk


def ip_paketi(kaynak, varis, proto, yuk):
    h = struct.pack(">BBHHHBBH", 0x45, 0, 20 + len(yuk), 0, 0, 64, proto, 0) + kaynak + varis
    return h[:10] + struct.pack(">H", saglama(h)) + h[12:] + yuk


def udp_paketi(kp, vp, yuk, boy=None, sag=0):
    return struct.pack(">HHHH", kp, vp, 8 + len(yuk) if boy is None else boy, sag) + yuk


def dhcp_cevabi(soru, tur, adres, sure, op=2, kimlik_boz=False, mac_boz=False, cerez_boz=False, sunucu=GECIT,
                sunucusuz=False, suresiz=False, maske=MASKE, tasan=False, sonsuz=False, gecit=GECIT, dns=DNS):
    m = bytearray(240)
    m[0], m[1], m[2] = op, 1, 6
    m[4:8] = soru[4:8]
    if kimlik_boz:
        m[7] ^= 1
    m[16:20] = adres
    m[28:34] = soru[28:34]
    if mac_boz:
        m[33] ^= 1
    m[236:240] = bytes((0 if cerez_boz else 99, 130, 83, 99))
    s = bytes((53, 1, tur))
    if not sunucusuz:
        s += bytes((54, 4)) + sunucu
    s += bytes((1, 4)) + maske + bytes((3, 4)) + gecit + bytes((6, 4)) + dns
    if not suresiz:
        s += bytes((51, 4)) + struct.pack(">I", sure)
    if tasan:
        s += bytes((12, 200, 65, 65))
    if not sonsuz:
        s += b"\xff"
    return bytes(m) + s


def secenekler(m):
    """DHCP secenekleri: {kod: deger}."""
    s, i = {}, 240
    while i + 1 < len(m) and m[i] != 255:
        if m[i] == 0:
            i += 1
            continue
        s[m[i]] = m[i + 2:i + 2 + m[i + 1]]
        i += 2 + m[i + 1]
    return s


class Lan:
    def __init__(self, soket):
        self.soket = soket
        self.kesif = self.istek = self.yenileme = 0
        self.kimlikler = set()
        self.kira_ani = self.red_ani = self.sessiz_bitis = 0.0
        self.tutulan_kimlik = None
        self.teklif = None
        self.hedef_mac = None

    def yolla(self, c):
        self.soket.sendto(c, QEMU)

    def dhcp(self, soru, tur, adres, sure, kp=67, udp_boy=None, udp_sag=0, **bozma):
        yuk = udp_paketi(kp, 68, dhcp_cevabi(soru, tur, adres, sure, **bozma), udp_boy, udp_sag)
        self.yolla(cerceve(YAYIN_MAC, 0x0800, ip_paketi(GECIT, YAYIN_IP, 17, yuk)))

    def teklif_et(self, m, adres, sure):
        self.teklif = adres
        self.dhcp(m, TEKLIF, adres, sure)

    def kesif_cevapla(self, m):
        self.kesif += 1
        kimlik = bytes(m[4:8])
        tuzak = kimlik in self.kimlikler or time.monotonic() - self.red_ani < RED_ARALIK_S
        self.kimlikler.add(kimlik)
        if tuzak:
            self.teklif_et(m, KOTU, 3600)
        elif time.monotonic() < self.sessiz_bitis:
            return
        elif self.kesif == 1:
            boy = len(dhcp_cevabi(m, TEKLIF, KOTU, 20)) + 8
            for bozma in (dict(kimlik_boz=True), dict(mac_boz=True), dict(cerez_boz=True), dict(op=1), dict(tasan=True),
                          dict(sonsuz=True), dict(sunucusuz=True), dict(suresiz=True), dict(maske=bytes(4)),
                          dict(maske=ip(128, 0, 0, 0)), dict(maske=ip(255, 0, 255, 0)), dict(kp=68), dict(udp_sag=0x1234),
                          dict(udp_boy=boy + 20), dict(udp_boy=4)):
                self.dhcp(m, TEKLIF, KOTU, 20, **bozma)
            for adres in (ip(127, 0, 0, 1), ip(224, 0, 0, 1), bytes(4), ip(192, 168, 50, 0), ip(192, 168, 50, 255)):
                self.dhcp(m, TEKLIF, adres, 20)
            self.dhcp(m, ONAY, KOTU, 20)
            self.dhcp(m, RED, KOTU, 20)
        elif self.kesif == 2:
            self.teklif_et(m, ip(192, 168, 50, 10), 20)
        elif self.istek < 2:
            self.teklif_et(m, ip(192, 168, 50, 20), 20)
        elif self.yenileme < 3:
            self.teklif_et(m, ip(192, 168, 50, 30), 20)
        else:
            self.teklif_et(m, ip(192, 168, 50, 40), 3600)

    def istek_cevapla(self, m):
        s = secenekler(m)
        # Bozuk bir cevabi kabul eden istemci o adresi ister: tuzak onaylar, sira bozulur ve gorunur.
        if 50 in s and (s[50] != self.teklif or s[50] == KOTU):
            self.dhcp(m, ONAY, s[50], 3600)
            return
        if s.get(50) != self.teklif or s.get(54) != GECIT:
            return
        kimlik = bytes(m[4:8])
        if self.istek == 0:
            self.istek = 1
            self.red_ani = time.monotonic()
            self.dhcp(m, RED, KOTU, 0)
        elif self.istek == 1:
            # Ilk istek yanitsiz: istemci ayni kimlikle yinelemeli.
            self.istek, self.tutulan_kimlik = 2, kimlik
        elif self.istek == 2:
            if kimlik != self.tutulan_kimlik:
                return
            self.istek = 3
            self.dhcp(m, RED, KOTU, 0, sunucu=BASKA_SUNUCU)
            self.dhcp(m, ONAY, KOTU, 20, sunucu=BASKA_SUNUCU)
            self.dhcp(m, ONAY, KOTU, 20, kimlik_boz=True)
            self.dhcp(m, ONAY, KOTU, 20, maske=bytes(4))
            self.dhcp(m, TEKLIF, KOTU, 20)
            self.dhcp(m, ONAY, ip(192, 168, 50, 20), 20)
            self.dhcp(m, RED, KOTU, 0)
            self.kira_ani = time.monotonic()
        elif self.teklif == ip(192, 168, 50, 40):
            self.dhcp(m, ONAY, self.teklif, 3600, gecit=ip(10, 0, 0, 1), dns=ip(127, 0, 0, 1))
        else:
            self.dhcp(m, ONAY, self.teklif, 20)
            self.kira_ani = time.monotonic()

    def yenileme_cevapla(self, m):
        # Yenilemede RFC 2131: istenen adres ve sunucu secenegi olmaz.
        s = secenekler(m)
        if 50 in s or 54 in s:
            return
        adres = bytes(m[12:16])
        if time.monotonic() - self.kira_ani < YENILEME_ALT_S:
            self.dhcp(m, ONAY, KOTU, 3600)
        elif adres == ip(192, 168, 50, 30):
            self.yenileme = 3
            self.dhcp(m, ONAY, KOTU, 20, sunucu=BASKA_SUNUCU)
            self.dhcp(m, RED, KOTU, 0)
        elif self.yenileme == 0:
            # Ilk paket kayboldu sayilir: tek kayip kirayi dusurmemeli.
            self.yenileme = 1
        elif self.yenileme == 1:
            self.yenileme = 2
            self.dhcp(m, RED, KOTU, 0, sunucu=BASKA_SUNUCU)
            self.dhcp(m, ONAY, adres, 20)
            self.kira_ani = time.monotonic()
        else:
            self.sessiz_bitis = time.monotonic() + SESSIZLIK_S

    def isle(self, c):
        tur = struct.unpack(">H", c[12:14])[0]
        if tur == 0x0806 and c[21] == 1:
            soran_mac, soran_ip, aranan = c[6:12], c[28:32], c[38:42]
            yuk = bytes((0, 1, 8, 0, 6, 4, 0, 2)) + BIZIM_MAC + aranan + soran_mac + soran_ip
            self.yolla(cerceve(soran_mac, 0x0806, yuk))
            return
        if tur != 0x0800:
            return
        proto, kaynak, varis, kmac = c[23], c[26:30], c[30:34], c[6:12]
        if proto == 1 and c[34] == 8 and varis != SESSIZ:
            y = bytearray(c[34:])
            y[0] = 0
            y[2:4] = b"\0\0"
            y[2:4] = struct.pack(">H", saglama(bytes(y)))
            self.yolla(cerceve(kmac, 0x0800, ip_paketi(varis, kaynak, 1, bytes(y))))
            return
        if proto != 17:
            return
        kp, vp, boy = struct.unpack(">HHH", c[34:40])
        if vp == 53 and varis == DNS:
            q = c[42:]
            ct = q[:2] + bytes((0x81, 0x80, 0, 1, 0, 1, 0, 0, 0, 0)) + q[12:] + bytes((0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4, 9, 9, 9, 9))
            self.yolla(cerceve(kmac, 0x0800, ip_paketi(DNS, kaynak, 17, udp_paketi(53, kp, ct))))
            return
        if vp != 67 or kmac != c[70:76]:
            return
        sozde = kaynak + varis + bytes((0, 17)) + struct.pack(">H", boy)
        if saglama(sozde + c[34:34 + boy]) != 0 or c[52:54] != b"\x80\x00":
            return
        m = c[42:]
        t = secenekler(m).get(53, b"\0")[0]
        if t == 1:
            self.kesif_cevapla(m)
        elif t == 3 and any(m[12:16]):
            self.yenileme_cevapla(m)
        elif t == 3:
            self.istek_cevapla(m)


def main():
    soket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    soket.bind(BIZ)
    soket.settimeout(1)
    lan = Lan(soket)
    son = time.monotonic() + OMUR_S
    while time.monotonic() < son:
        try:
            c, _ = soket.recvfrom(4096)
        except (TimeoutError, ConnectionResetError):
            continue
        if len(c) >= 14:
            lan.isle(c)


if __name__ == "__main__":
    main()
