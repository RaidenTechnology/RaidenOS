# Sahte ESP32: QEMU'nun ikinci seri portuna (COM2, TCP sunucu) baglanir ve satir
# tabanli bir kart gibi cevap verir. Konuktaki /prog/kart'in gonderdigi satirlari
# sirayla denetler; sonucu ikinci argumandaki gunluge yazar.
#   python tools/sahte-kart.py <port> <gunluk>
import re
import socket
import sys
import time

BEKLENEN = ['ping', 'bilgi', 'led 1', 'yanki \u011f\u00fc\u015f\u0130\u0131 merhaba', 'sessiz', 'uzun', 'akis 300', 'sel 6000', 'ping', 'ping', 'selam', 'bitti']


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
    elif satir.startswith('sel '):
        s.sendall(b'x' * int(satir[4:]) + b'\n')
    elif satir == 'bitti':
        s.sendall(b'hoscakal\r\n')
    else:
        s.sendall(('? %s\r\n' % satir).encode('utf-8'))


def main():
    port, gunluk = int(sys.argv[1]), sys.argv[2]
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
                    if alinan == BEKLENEN:
                        kaydet('sahte kart: %d/%d satir tamam' % (len(alinan), len(BEKLENEN)))
                    else:
                        kaydet('HATA sira: %r' % alinan)
                    time.sleep(1)
                    return
    except Exception as e:
        kaydet('HATA istisna %s: %s' % (type(e).__name__, e))


main()
