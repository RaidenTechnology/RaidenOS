# Sahte ESP32: QEMU'nun ikinci seri portuna (COM2, TCP sunucu) baglanir ve satir
# tabanli bir kart gibi cevap verir. Konuktaki /prog/kart'in gonderdigi satirlari
# sirayla denetler; sonucu ikinci argumandaki gunluge yazar.
#   python tools/sahte-kart.py <port> <gunluk> [kart|cizici|mantik]
import math
import re
import socket
import sys
import time

BEKLENEN = {
    'kart': ['ping', 'bilgi', 'led 1', 'yanki \u011f\u00fc\u015f\u0130\u0131 merhaba', 'sessiz', 'uzun', 'akis 300', 'sel 6000', 'ping', 'ping', 'selam', 'bitti'],
    'cizici': ['dalga 400', 'dalga 900', 'bitti'],
    'mantik': ['mantik 50', 'mantik 600', 'mantik 900', 'bitti'],
}


def baglan(port):
    son = time.time() + 300
    while True:
        try:
            return socket.create_connection(('127.0.0.1', port), timeout=5)
        except OSError:
            if time.time() > son:
                raise
            time.sleep(0.2)


def cevap(s, satir, durum):
    if satir == 'ping':
        s.sendall(b'pong\r\n')
    elif satir == 'bilgi':
        s.sendall(b'ESP32-sahte v1 240MHz\r\n')
    elif satir.startswith('led '):
        durum['led'] = satir[4:]
        s.sendall(('led=%s\r\n' % durum['led']).encode())
    elif satir.startswith('yanki '):
        s.sendall(('yanki: %s\r\n' % satir[6:]).encode('utf-8'))
    elif satir == 'sessiz':
        pass
    elif satir == 'uzun':
        s.sendall(b'u' * 400 + b'\r\n')
    elif satir.startswith('akis '):
        n = int(satir[5:])
        s.sendall(b''.join(b'deger %d\r\n' % i for i in range(n)))
    elif satir.startswith('dalga '):
        # Iki kanal: 50 orneklik sinus (genlik 100) ve 50 orneklik kare dalga (+-100);
        # 100. ornekten once cozulemeyen, 200. ornekten once 256 bayti asan (kesilirse
        # gecerli gorunen) birer satir araya girer. Gercek kart gibi 115200
        # baud hizinda (~11.5 KB/s) gonderilir; konuktaki alim halkasi 4 KB.
        parca = []
        for i in range(int(satir[6:])):
            if i == 100:
                parca.append(b'gurultu ???\r\n')
            if i == 200:
                parca.append(b'sin:500 kare:500' + b' ' * 290 + b'\r\n')
            kare = 100 if (i // 25) % 2 == 0 else -100
            parca.append(b'sin:%d kare:%d\r\n' % (round(100 * math.sin(2 * math.pi * i / 50)), kare))
        veri = b''.join(parca)
        for k in range(0, len(veri), 256):
            s.sendall(veri[k:k + 256])
            time.sleep(256 / 11520)
    elif satir.startswith('mantik '):
        # Mantik analizoru: D0-D2 ikili sayac (yarim periyot 10, 20, 40 ornek), D3 50 ornekte
        # 5 ornek yuksek, D4 hep 1, D5 302. ornekte yukselir. Ilk 100 ornek satir basina bir
        # (kucuk harf), sonrasi satir basina 5 (0x ve buyuk harf, bosluk ve virgul karisik). 50. ornekten once
        # cozulemeyen, 150. ornekten once uc haneli deger tasiyan, 200. ornekten once 256
        # bayti asan birer satir araya girer.
        n = int(satir[7:])
        deger = [(i // 10) % 2 | ((i // 20) % 2) << 1 | ((i // 40) % 2) << 2 | (i % 50 < 5) << 3 | 1 << 4 | (i >= 302) << 5 for i in range(n)]
        parca = []
        i = 0
        while i < n:
            if i == 50:
                parca.append(b'gurultu ???\r\n')
            if i == 150:
                parca.append(b'3 1ff 1\r\n')
            if i == 200:
                parca.append(b'1 ' * 150 + b'\r\n')
            if i < 100:
                parca.append(b'%x\r\n' % deger[i])
                i += 1
                continue
            bicim = b'0x%02X' if (i // 5) % 2 == 0 else b'%02x'
            ayirac = b',' if (i // 5) % 3 == 0 else b' '
            parca.append(ayirac.join(bicim % d for d in deger[i:i + 5]) + b'\r\n')
            i += 5
        veri = b''.join(parca)
        for k in range(0, len(veri), 256):
            s.sendall(veri[k:k + 256])
            time.sleep(256 / 11520)
    elif satir.startswith('sel '):
        s.sendall(b'x' * int(satir[4:]) + b'\n')
    elif satir == 'bitti':
        s.sendall(b'hoscakal\r\n')
    else:
        s.sendall(('? %s\r\n' % satir).encode('utf-8'))


def main():
    port, gunluk = int(sys.argv[1]), sys.argv[2]
    beklenen = BEKLENEN[sys.argv[3] if len(sys.argv) > 3 else 'kart']
    g = open(gunluk, 'w', encoding='utf-8')

    def kaydet(m):
        g.write(m + '\n')
        g.flush()

    try:
        s = baglan(port)
        s.settimeout(None)
        kaydet('sahte kart: baglandi')
        tampon = b''
        alinan = []
        durum = {}
        while True:
            parca = s.recv(4096)
            if not parca:
                kaydet('sahte kart: QEMU kapatti')
                break
            tampon += parca
            while b'\n' in tampon:
                ham, tampon = tampon.split(b'\n', 1)
                satir = ham.rstrip(b'\r').decode('utf-8', 'replace')
                # OVMF acilista ekrani her seri porta da yazar; son satiri satirsonu olmadan
                # kalir ve ilk komutun basina yapisir: denetim dizilerini atip kalan metne bakilir.
                satir = re.sub(r'\x1b\[[0-9;=?]*[A-Za-z]', '', satir)
                if satir.startswith('BdsDxe') or not satir:
                    continue
                alinan.append(satir)
                kaydet('alindi: ' + satir)
                cevap(s, satir, durum)
                if satir == 'bitti':
                    if alinan == beklenen:
                        kaydet('sahte kart: %d/%d satir tamam' % (len(alinan), len(beklenen)))
                    else:
                        kaydet('HATA sira: %r' % alinan)
                    time.sleep(1)
                    return
    except Exception as e:
        kaydet('HATA istisna %s: %s' % (type(e).__name__, e))


main()
