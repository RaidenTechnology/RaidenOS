#!/usr/bin/env python3
# AirBlade panosunu konuktaki sunucuya karsi uctan uca sinar (tum-testler.ps1 'airblade').
#     python airblade-istemci.py <port> <seri.log> <gunluk>
# Parmak izini ve esleme kodunu seri.log'dan okur: ekrana bakan kullanicinin yerine gecer.
# Yalnizca 127.0.0.1'e (QEMU hostfwd) baglanir.
import hashlib
import re
import socket
import ssl
import sys
import time

PORT = int(sys.argv[1])
SERI = sys.argv[2]
GUNLUK = open(sys.argv[3], 'w', encoding='utf-8')
BASARI = 0
TOPLAM = 0
CEREZ = re.compile(r'^__Host-ab=([0-9a-f]{64}); Path=/; Secure; HttpOnly; SameSite=Strict$')


BASLA = time.time()


def yaz(s):
    GUNLUK.write('%6.1f %s\n' % (time.time() - BASLA, s))
    GUNLUK.flush()


def seri():
    try:
        return open(SERI, encoding='utf-8', errors='replace').read()
    except OSError:
        return ''


def bekle_seri(desen, adet, sure):
    bitis = time.time() + sure
    while time.time() < bitis:
        b = re.findall(desen, seri())
        if len(b) >= adet:
            return b
        time.sleep(0.2)
    raise TimeoutError('seri satiri yok: %s x%d' % (desen, adet))


class Oturum:
    def __init__(self):
        self.iz = None
        self.makine = '127.0.0.1:%d' % PORT

    def baglan(self):
        b = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        b.check_hostname = False
        b.verify_mode = ssl.CERT_NONE
        b.minimum_version = ssl.TLSVersion.TLSv1_3
        bitis = time.time() + 30
        while True:
            try:
                ham = socket.create_connection(('127.0.0.1', PORT), timeout=15)
                s = b.wrap_socket(ham)
                break
            except (OSError, ssl.SSLError):
                if time.time() > bitis:
                    raise
                time.sleep(0.5)
        der = s.getpeercert(binary_form=True)
        iz = ':'.join('%02X' % x for x in hashlib.sha256(der).digest())
        if iz != self.iz:
            s.close()
            raise ValueError('parmak izi farkli: %s' % iz[:23])
        return s

    def gonder(self, veri, bekle_s=0.0, kapat=None, kalan=b''):
        s = self.baglan()
        if kapat == 'tls':
            s.unwrap()
            s.close()
            return None
        if kapat == 'tcp':
            s.close()
            return None
        s.sendall(veri)
        if kalan:
            time.sleep(0.5)
            s.sendall(kalan)
        if bekle_s:
            time.sleep(bekle_s)
        g = b''
        while True:
            try:
                k = s.recv(65536)
            except (ssl.SSLError, OSError):
                break
            if not k:
                break
            g += k
        s.close()
        bas, _, govde = g.partition(b'\r\n\r\n')
        satirlar = bas.decode('latin-1').split('\r\n')
        kod = int(satirlar[0].split(' ')[1])
        alan = {}
        for sat in satirlar[1:]:
            a, _, d = sat.partition(':')
            alan.setdefault(a.strip().lower(), []).append(d.strip())
        if alan.get('content-length') != [str(len(govde))]:
            raise ValueError('Content-Length tutmuyor')
        return kod, alan, govde.decode('utf-8')

    def istek(self, yontem, yol, govde=b'', cerez=None, koken='dogru', ek=b'', bol=False):
        b = b'%s %s HTTP/1.1\r\nHost: %s\r\n' % (yontem.encode(), yol.encode(), self.makine.encode())
        if koken == 'dogru':
            b += b'Origin: https://%s\r\n' % self.makine.encode()
        elif koken:
            b += b'Origin: %s\r\n' % koken.encode()
        if cerez:
            b += b'Cookie: theme=dark; __Host-ab=%s\r\n' % cerez.encode()
        if yontem == 'POST':
            b += b'Content-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\n' % len(govde)
        if bol:
            return self.gonder(b + ek + b'\r\n', kalan=govde)
        return self.gonder(b + ek + b'\r\n' + govde)


def dene(ad, f):
    global BASARI, TOPLAM
    TOPLAM += 1
    try:
        f()
        BASARI += 1
        yaz('tamam: ' + ad)
    except Exception as h:
        yaz('HATA: %s: %r' % (ad, h))


def kod_bekle(kod, alan, govde, beklenen, icerik=None):
    if kod != beklenen:
        raise ValueError('kod %d, beklenen %d' % (kod, beklenen))
    if icerik and icerik not in govde:
        raise ValueError('govdede yok: %s' % icerik)


def guvenlik(alan):
    for a in ('content-security-policy', 'x-content-type-options', 'cache-control', 'x-frame-options', 'referrer-policy'):
        if a not in alan:
            raise ValueError('eksik alan: ' + a)
    if "default-src 'none'" not in alan['content-security-policy'][0] or alan['cache-control'] != ['no-store']:
        raise ValueError('guvenlik alani zayif')
    if alan.get('connection') != ['close'] or 'strict-transport-security' in alan:
        raise ValueError('baglanti alani')


def ilk_tur(o):
    durum = {}

    def ana():
        kod, alan, govde = o.istek('GET', '/')
        kod_bekle(kod, alan, govde, 200, 'name="kod"')
        if o.iz not in govde.replace('<wbr>', '') or 'text/html; charset=utf-8' not in alan['content-type']:
            raise ValueError('esleme sayfasi')
        guvenlik(alan)

    def logo():
        kod, alan, govde = o.istek('GET', '/logo.svg')
        kod_bekle(kod, alan, govde, 200)
        if alan['content-type'] != ['image/svg+xml'] or not govde.startswith('<svg') or not govde.endswith('</svg>'):
            raise ValueError('logo')

    def stil():
        kod, alan, govde = o.istek('GET', '/stil.css')
        kod_bekle(kod, alan, govde, 200, 'color-scheme:dark')

    def yetkisiz():
        kod, alan, govde = o.istek('GET', '/durum')
        kod_bekle(kod, alan, govde, 401)
        if govde != '{"eslendi":false}':
            raise ValueError(govde)

    def ham(veri, beklenen, bekle_s=0.0):
        def f():
            kod, alan, govde = o.gonder(veri, bekle_s)
            kod_bekle(kod, alan, govde, beklenen)
        return f

    def alanli(yontem, yol, beklenen, izin):
        def f():
            kod, alan, govde = o.istek(yontem, yol)
            kod_bekle(kod, alan, govde, beklenen)
            if alan.get('allow') != [izin]:
                raise ValueError('Allow')
        return f

    def es(govde, beklenen, icerik=None, koken='dogru', gecikme=False):
        def f():
            bas = time.time()
            kod, alan, g = o.istek('POST', '/esle', govde.encode(), koken=koken)
            kod_bekle(kod, alan, g, beklenen, icerik)
            if gecikme and time.time() - bas < 0.9:
                raise ValueError('yanlis kod gecikmesiz cevaplandi')
        return f

    def yenilendi():
        es('kod=000000' if durum['kod'] != '000000' else 'kod=000001', 403, 'üç kez')()
        durum['yeni'] = bekle_seri(r'airblade: esleme kodu (\d{6})', durum['adet'] + 1, 15)[-1]

    def eslesti():
        kod, alan, govde = o.istek('POST', '/esle', ('kod=' + durum['yeni']).encode(), bol=True)
        kod_bekle(kod, alan, govde, 303)
        m = CEREZ.match(alan.get('set-cookie', [''])[0])
        if not m or alan.get('location') != ['/']:
            raise ValueError('cerez: %r' % alan.get('set-cookie'))
        durum['cerez'] = m.group(1)

    def yetkili_durum():
        kod, alan, govde = o.istek('GET', '/durum', cerez=durum['cerez'])
        kod_bekle(kod, alan, govde, 200, '"eslendi":true')
        if alan['content-type'] != ['application/json']:
            raise ValueError('json')

    def sahte(c):
        return c[:-1] + ('0' if c[-1] != '0' else '1')

    def bozuk_cerez():
        kod, alan, govde = o.istek('GET', '/durum', cerez=sahte(durum['cerez']))
        kod_bekle(kod, alan, govde, 401)

    def sahte_pano():
        kod, alan, govde = o.istek('GET', '/', cerez=sahte(durum['cerez']))
        kod_bekle(kod, alan, govde, 403, 'başka bir cihazla')

    m = o.makine.encode()
    dene('1 ana sayfa', ana)
    dene('2 logo', logo)
    dene('3 stil', stil)
    dene('4 yetkisiz durum', yetkisiz)
    dene('5 yok', lambda: kod_bekle(*o.istek('GET', '/yok'), 404))
    dene('6 POST /', alanli('POST', '/', 405, 'GET'))
    dene('7 GET /esle', alanli('GET', '/esle', 405, 'POST'))
    dene('8 yontem', ham(b'BREW / HTTP/1.1\r\nHost: %s\r\n\r\n' % m, 501))
    dene('9 surum', ham(b'GET / HTTP/2.0\r\nHost: %s\r\n\r\n' % m, 505))
    dene('10 makinesiz', ham(b'GET / HTTP/1.1\r\n\r\n', 400))
    dene('11 parcali', ham(b'POST /esle HTTP/1.1\r\nHost: %s\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n' % m, 501))
    dene('12 dev baslik', ham(b'GET / HTTP/1.1\r\nHost: %s\r\nX: %s\r\n\r\n' % (m, b'a' * 5000), 431))
    dene('13 uzun yol', ham(b'GET /%s HTTP/1.1\r\nHost: %s\r\n\r\n' % (b'b' * 200, m), 414))
    dene('14 uzunluksuz', ham(b'POST /esle HTTP/1.1\r\nHost: %s\r\n\r\n' % m, 411))
    dene('15 dev govde', ham(b'POST /esle HTTP/1.1\r\nHost: %s\r\nContent-Length: 5000\r\n\r\n' % m, 413))
    dene('16 yavas istemci', ham(b'GET / HTTP/1.1\r\n', 408, 7))
    durum['ilk'] = bekle_seri(r'airblade: esleme kodu (\d{6})', 1, 5)[-1]
    durum['kod'] = durum['ilk']
    durum['adet'] = len(re.findall(r'airblade: esleme kodu (\d{6})', seri()))
    yanlis = 'kod=%06d' % ((int(durum['kod']) + 1) % 1000000)
    dene('17 kokensiz', es('kod=' + durum['kod'], 403, koken=None))
    dene('18 yabanci koken', es('kod=' + durum['kod'], 403, koken='https://saldirgan.test'))
    dene('19 yanlis kod', es(yanlis, 403, 'Kod yanlış', gecikme=True))
    dene('20 yanlis kod', es(yanlis, 403, 'Kod yanlış'))
    dene('21 kod yenilendi', yenilendi)
    dene('22 eski kod', lambda: es('kod=' + durum['ilk'], 403, 'Kod yanlış')() if durum['ilk'] != durum.get('yeni') else None)
    dene('23 eslesti', eslesti)
    dene('24 yetkili durum', yetkili_durum)
    dene('25 pano', lambda: kod_bekle(*o.istek('GET', '/', cerez=durum['cerez']), 200, 'Bu cihaz eşlendi'))
    dene('26 bozuk cerez', bozuk_cerez)
    dene('27 baska cihaz', lambda: kod_bekle(*o.istek('GET', '/'), 403, 'başka bir cihazla'))
    dene('28 ikinci esleme', es('kod=' + durum['yeni'], 409))
    dene('29 sorgulu pano', lambda: kod_bekle(*o.istek('GET', '/?a=b', cerez=durum['cerez']), 200, 'Bu cihaz eşlendi'))
    dene('30 sahte cerezle pano', sahte_pano)
    dene('31 istek yok, close_notify', lambda: o.gonder(b'', kapat='tls'))
    dene('32 istek yok, tcp kapandi', lambda: o.gonder(b'', kapat='tcp'))


def ikinci_tur(o):
    desen = r'airblade: esleme kodu (\d{6})'
    once = len(re.findall(desen, seri()))

    def yanlis(i, beklenen, icerik):
        def f():
            kod = re.findall(desen, seri())[-1]
            g = 'kod=%06d' % ((int(kod) + 1) % 1000000)
            kod_bekle(*o.istek('POST', '/esle', g.encode()), beklenen, icerik)
            if i in (3, 6):
                bekle_seri(desen, once + i // 3, 15)
        return f

    for i in range(1, 9):
        dene('k%d yanlis' % i, yanlis(i, 403, 'üç kez' if i % 3 == 0 else 'Kod yanlış'))
    dene('k9 kilitlendi', yanlis(9, 423, 'Eşleme kilitlendi'))
    son = re.findall(desen, seri())[-1]
    dene('k10 kilitli dogru kod', lambda: kod_bekle(*o.istek('POST', '/esle', ('kod=' + son).encode()), 423, 'Eşleme kilitlendi'))


def main():
    o = Oturum()
    try:
        o.iz = bekle_seri(r'airblade: parmak izi ([0-9A-F:]{95})', 1, 90)[-1]
        bekle_seri(r'airblade: 8443 dinleniyor', 1, 10)
        ilk_tur(o)
        bekle_seri(r'airblade: bitti', 1, 30)
        o.iz = bekle_seri(r'airblade: parmak izi ([0-9A-F:]{95})', 2, 120)[-1]
        bekle_seri(r'airblade: 8443 dinleniyor', 2, 10)
        ikinci_tur(o)
    except Exception as h:
        yaz('HATA: akis: %r' % h)
    yaz('istemci: %d/%d tamam' % (BASARI, TOPLAM))


main()
