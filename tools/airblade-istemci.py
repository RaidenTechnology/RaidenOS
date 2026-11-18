#!/usr/bin/env python3
# AirBlade panosunu konuktaki sunucuya karsi uctan uca sinar (tum-testler.ps1 'airblade').
#     python airblade-istemci.py <port> <seri.log> <gunluk> [aktarim1|aktarim2|ozellik]
# aktarim1: bos FAT32 diskte +yaz ile yukleme/indirme; aktarim2: ayni diskle yeniden acilis, +yaz yok;
# ozellik: on planda calisan AirBlade'e terminalden yazilan ozellik isteklerini yardimci uygulama gibi karsilar.
# Parmak izini ve esleme kodunu seri.log'dan okur: ekrana bakan kullanicinin yerine gecer.
# Yalnizca 127.0.0.1'e (QEMU hostfwd) baglanir.
import hashlib
import os
import re
import socket
import ssl
import sys
import time

PORT = int(sys.argv[1])
SERI = sys.argv[2]
GUNLUK = open(sys.argv[3], 'w', encoding='utf-8')
KIP = sys.argv[4] if len(sys.argv) > 4 else 'pano'
VERI = hashlib.shake_256(b'airblade aktarim').digest(300000)
KONUK = b'RaidenOS tarafindan paylasildi'
TELEFON = 'tur=telefon&sistem=Android%2014&tarayici=Chrome%20131&dil=tr-TR&saat=Europe%2FIstanbul&en=1080&boy=2400&oran=275&dokunma=5&cekirdek=8&bellek=4096&pil=80&sarj=1'
TURKCE = 'T\u00fcrk\u00e7e \u011f\u00fc\u015f & \'not\'.txt'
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

    def gonder(self, veri, bekle_s=0.0, kapat=None, kalan=b'', ham=False):
        s = self.baglan()
        if kapat == 'tls':
            s.unwrap()
            s.close()
            return None
        if kapat == 'tcp':
            s.close()
            return None
        s.sendall(veri)
        if kapat == 'yarim':
            time.sleep(0.5)
            s.close()
            return None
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
        return kod, alan, govde if ham else govde.decode('utf-8')

    def istek(self, yontem, yol, govde=b'', cerez=None, koken='dogru', ek=b'', bol=False, ham=False, uzunluk=None, kapat=None):
        b = b'%s %s HTTP/1.1\r\nHost: %s\r\n' % (yontem.encode(), yol.encode(), self.makine.encode())
        if koken == 'dogru':
            b += b'Origin: https://%s\r\n' % self.makine.encode()
        elif koken:
            b += b'Origin: %s\r\n' % koken.encode()
        if cerez:
            b += b'Cookie: theme=dark; __Host-ab=%s\r\n' % cerez.encode()
        if yontem == 'POST':
            b += b'Content-Type: application/x-www-form-urlencoded\r\nContent-Length: %d\r\n' % (len(govde) if uzunluk is None else uzunluk)
        if bol:
            return self.gonder(b + ek + b'\r\n', kalan=govde, ham=ham)
        return self.gonder(b + ek + b'\r\n' + govde, ham=ham, kapat=kapat)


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


def esles(o, adet):
    kod = bekle_seri(r'airblade: esleme kodu (\d{6})', adet, 15)[-1]
    k, alan, _ = o.istek('POST', '/esle', ('kod=' + kod).encode())
    m = CEREZ.match(alan.get('set-cookie', [''])[0])
    if k != 303 or not m:
        raise ValueError('esleme: %d' % k)
    return m.group(1)


def liste(o, c):
    import json
    kod, alan, govde = o.istek('GET', '/dosyalar', cerez=c)
    kod_bekle(kod, alan, govde, 200)
    if alan['content-type'] != ['application/json']:
        raise ValueError('json')
    j = json.loads(govde)
    return j['yukleme'], {d['ad']: d['boy'] for d in j['dosyalar']}


def indir(o, c, ad, beklenen):
    from urllib.parse import quote
    kod, alan, govde = o.istek('GET', '/indir/' + quote(ad, safe=''), cerez=c, ham=True)
    kod_bekle(kod, alan, govde, 200)
    if alan['content-type'] != ['application/octet-stream']:
        raise ValueError('tur')
    if alan.get('content-disposition') != ["attachment; filename*=UTF-8''" + quote(ad, safe='-._~')]:
        raise ValueError('disposition: %r' % alan.get('content-disposition'))
    if govde != beklenen:
        raise ValueError('icerik farkli: %d bayt' % len(govde))


def aktarim1(o):
    from urllib.parse import quote
    d = {}
    tr = quote(TURKCE, safe='')
    open(os.path.join(os.path.dirname(sys.argv[3]), 'aktarim-veri.bin'), 'wb').write(VERI)

    def esle():
        d['c'] = esles(o, 1)

    def ilk_liste():
        if liste(o, d['c']) != (True, {'konuk.txt': len(KONUK)}):
            raise ValueError('ilk liste: %r' % (liste(o, d['c']),))

    def yukle(yol, govde, beklenen, icerik=None, cerez=True, koken='dogru', bol=False, uzunluk=None):
        def f():
            kod, alan, g = o.istek('POST', yol, govde, cerez=d['c'] if cerez else None, koken=koken, bol=bol, uzunluk=uzunluk)
            kod_bekle(kod, alan, g, beklenen, icerik)
        return f

    def yarim():
        if o.istek('POST', '/yukle/yarim.bin', VERI[:5000], cerez=d['c'], uzunluk=100000, kapat='yarim') is not None:
            raise ValueError('cevap geldi')
        bekle_seri(r'airblade: yukleme yarida kaldi yarim\.bin', 1, 20)

    def dolu():
        y, l = liste(o, d['c'])
        if not y or l != {'konuk.txt': len(KONUK), 'veri.bin': len(VERI), TURKCE: 17}:
            raise ValueError('liste: %r' % l)

    def pano():
        kod, alan, g = o.istek('GET', '/', cerez=d['c'])
        kod_bekle(kod, alan, g, 200, 'href="/indir/veri.bin" download>veri.bin</a><span>292 KB</span>')
        if 'T\u00fcrk\u00e7e \u011f\u00fc\u015f &amp; &#39;not&#39;.txt</a><span>17 B</span>' not in g or '/indir/' + quote(TURKCE, safe='-._~') not in g:
            raise ValueError('turkce ad')
        if '<script src="/pano.js"></script>' not in g or 'Dosya gönder' not in g:
            raise ValueError('yukleme dugmesi')

    def betik():
        kod, alan, g = o.istek('GET', '/pano.js')
        kod_bekle(kod, alan, g, 200, "fetch('/yukle/'+encodeURIComponent(f.name)")
        if "if(!document.getElementById('cihaz'))" not in g or "fetch('/cihaz'" not in g:
            raise ValueError('cihaz betigi')
        if alan['content-type'] != ['text/javascript; charset=utf-8'] or "script-src 'self'" not in alan['content-security-policy'][0]:
            raise ValueError('betik turu')

    def kotu_indir(yol):
        return lambda: kod_bekle(*o.istek('GET', yol, cerez=d['c']), 400, 'Dosya adı geçersiz')

    dene('a1 esleme', esle)
    dene('a2 ilk liste, alt dizin gizli', ilk_liste)
    dene('a3 eslenmeden liste', lambda: kod_bekle(*o.istek('GET', '/dosyalar'), 401))
    dene('a4 parcali yukleme', yukle('/yukle/veri.bin', VERI, 201, 'Yüklendi', bol=True))
    dene('a5 turkce ad', yukle('/yukle/' + tr, b'merhaba RaidenOS\n', 201))
    dene('a6 ayni ad', yukle('/yukle/veri.bin', b'x', 409, 'zaten var'))
    dene('a7 kokensiz', yukle('/yukle/x.bin', b'x', 403, koken=None))
    dene('a8 eslenmeden', yukle('/yukle/x.bin', b'x', 401, cerez=False))
    dene('a9 egik cizgi', yukle('/yukle/a%2Fb', b'x', 400, 'Dosya adı geçersiz'))
    dene('a10 ust dizin', yukle('/yukle/%2E%2E', b'x', 400))
    dene('a11 dev govde', yukle('/yukle/dev.bin', b'', 413, uzunluk=8388609))
    dene('a12 yarim yukleme', yarim)
    dene('a13 dolu liste', dolu)
    dene('a14 indir', lambda: indir(o, d['c'], 'veri.bin', VERI))
    dene('a15 turkce indir', lambda: indir(o, d['c'], TURKCE, b'merhaba RaidenOS\n'))
    dene('a16 yok ve dizin', lambda: [kod_bekle(*o.istek('GET', y, cerez=d['c']), 404) for y in ('/indir/yok.bin', '/indir/alt')])
    dene('a17 eslenmeden indir', lambda: kod_bekle(*o.istek('GET', '/indir/veri.bin'), 401))
    dene('a18 dizin disi', kotu_indir('/indir/..%2Fdenetim.kayit'))
    dene('a19 sifir bayt', kotu_indir('/indir/a%00b'))
    dene('a20 pano', pano)
    dene('a21 betik', betik)
    dene('a22 GET /yukle', lambda: kod_bekle(*o.istek('GET', '/yukle/x.bin', cerez=d['c']), 405))
    dene('a23 POST /indir', lambda: kod_bekle(*o.istek('POST', '/indir/veri.bin', cerez=d['c']), 405))
    dene('a24 buyuk form', lambda: kod_bekle(*o.istek('POST', '/esle', b'k' * 2000), 413))
    dene('a25 konuk indir', lambda: indir(o, d['c'], 'konuk.txt', KONUK))


def duz_http():
    with socket.create_connection(('127.0.0.1', PORT), timeout=15) as s:
        s.sendall(b'GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n')
        try:
            v = s.recv(64)
        except (ConnectionResetError, socket.timeout):
            v = b''
    if v.startswith(b'HTTP/'):
        raise ValueError('sifresiz istege cevap: %r' % v)


def aktarim2(o):
    d = {}

    def esle():
        d['c'] = esles(o, 1)

    def kalici():
        y, l = liste(o, d['c'])
        if y or l != {'konuk.txt': len(KONUK), 'veri.bin': len(VERI), TURKCE: 17}:
            raise ValueError('liste: %r %r' % (y, l))

    def kapali():
        kod, alan, g = o.istek('POST', '/yukle/yeni.bin', b'x', cerez=d['c'])
        kod_bekle(kod, alan, g, 403, 'Yükleme kapalı')

    def pano():
        kod, alan, g = o.istek('GET', '/', cerez=d['c'])
        kod_bekle(kod, alan, g, 200, 'Yükleme kapalı')
        if 'Dosya gönder' in g or '<script src="/pano.js"></script>' not in g or 'id="cihaz"' in g:
            raise ValueError('pano: dugme ya da betik')

    def cihaz(govde, beklenen, icerik=None, cerez=True, koken='dogru'):
        def f():
            kod, alan, g = o.istek('POST', '/cihaz', govde.encode(), cerez=d['c'] if cerez else None, koken=koken)
            kod_bekle(kod, alan, g, beklenen, icerik)
        return f

    def bozuk():
        for g in (TELEFON + '&x=1', TELEFON + '&pil=5', TELEFON.replace('Android%2014', '%3Cb%3E')):
            cihaz(g, 400, 'Cihaz bilgisi geçersiz')()

    def telefon():
        cihaz(TELEFON.replace('sarj=1', 'sarj=0'), 200, 'Kaydedildi')()
        kod, alan, g = o.istek('GET', '/', cerez=d['c'])
        kod_bekle(kod, alan, g, 200, '<dt>Pil</dt><dd>%80, pilde</dd>')
        cihaz(TELEFON, 200, 'Kaydedildi')()
        bekle_seri(r'airblade: cihaz telefon, Android 14, Chrome 131, tr-TR, 1080x2400 @2,75, dokunma 5, 8 cekirdek, 4 GB, pil %80 sarjda, Europe/Istanbul', 1, 10)

    def cihaz_pano():
        kod, alan, g = o.istek('GET', '/', cerez=d['c'])
        kod_bekle(kod, alan, g, 200, '<h2>Bu cihaz</h2><dl id="cihaz"><dt>Tür</dt><dd>telefon</dd><dt>Sistem</dt><dd>Android 14</dd>'
                  '<dt>Tarayıcı</dt><dd>Chrome 131</dd><dt>Dil</dt><dd>tr-TR</dd><dt>Ekran</dt><dd>1080 × 2400, ölçek 2,75</dd>'
                  '<dt>Dokunma</dt><dd>5 nokta</dd><dt>Çekirdek</dt><dd>8</dd><dt>Bellek</dt><dd>4 GB</dd><dt>Pil</dt><dd>%80, şarjda</dd>'
                  '<dt>Saat dilimi</dt><dd>Europe/Istanbul</dd></dl><h2>Dosyalar</h2>')

    def guncelle():
        cihaz('tur=bilgisayar&sistem=Windows&tarayici=Firefox%20133&dil=en&saat=UTC&en=1920&boy=1080&oran=125&dokunma=0', 200, 'Kaydedildi')()
        kod, alan, g = o.istek('GET', '/', cerez=d['c'])
        kod_bekle(kod, alan, g, 200, '<dt>Tür</dt><dd>bilgisayar</dd><dt>Sistem</dt><dd>Windows</dd><dt>Tarayıcı</dt><dd>Firefox 133</dd>'
                  '<dt>Dil</dt><dd>en</dd><dt>Ekran</dt><dd>1920 × 1080, ölçek 1,25</dd><dt>Dokunma</dt><dd>yok</dd><dt>Saat dilimi</dt><dd>UTC</dd></dl>')

    dene('b1 esleme', esle)
    dene('b2 kalici liste', kalici)
    dene('b3 indir', lambda: indir(o, d['c'], 'veri.bin', VERI))
    dene('b4 yukleme kapali', kapali)
    dene('b5 pano', pano)
    dene('b6 cihaz eslenmeden', cihaz(TELEFON, 401, cerez=False))
    dene('b7 cihaz kokensiz', cihaz(TELEFON, 403, koken=None))
    dene('b8 GET /cihaz', lambda: kod_bekle(*o.istek('GET', '/cihaz', cerez=d['c']), 405))
    dene('b9 cihaz bozuk', bozuk)
    dene('b10 cihaz telefon', telefon)
    dene('b11 cihaz pano', cihaz_pano)
    dene('b12 cihaz guncelle', guncelle)
    dene('b13 duz http', duz_http)


YARDIMCI = 'tur=telefon&sistem=Android%2014&tarayici=AirBlade%201&dil=tr-TR&saat=Europe%2FIstanbul&en=1080&boy=2400&oran=275&dokunma=5'
OZELLIK_PLANI = [('fener', True, 'tamam', 1), ('sessiz', False, 'olmadi', 2), ('sessiz', False, 'reddetti', 4)]


def ozellik(o):
    # Android yardimci uygulamasinin yerine gecer: esler, durumunu yollar, terminalden gelen istekleri
    # plana gore uygular (tamam), uygulayamaz (olmadi) ya da kullanici reddeder (reddetti).
    import json
    d = {'durum': {'fener': '0', 'sessiz': '1', 'rahatsiz': 'x'}, 'onay': '', 'gorulen': []}

    def govde():
        return ('&'.join('%s=%s' % (a, d['durum'][a]) for a in ('fener', 'sessiz', 'rahatsiz')) + d['onay']).encode()

    def yokla():
        kod, alan, g = o.istek('POST', '/ozellik', govde(), cerez=d['c'])
        kod_bekle(kod, alan, g, 200)
        if alan['content-type'] != ['application/json']:
            raise ValueError('json')
        d['onay'] = ''
        return json.loads(g)

    def esle():
        bekle_seri(r'airblade: yardimci uygulama bagli degil', 1, 30)
        d['c'] = esles(o, 1)

    def cihaz():
        kod_bekle(*o.istek('POST', '/cihaz', YARDIMCI.encode(), cerez=d['c']), 200, 'Kaydedildi')

    def ilk():
        j = yokla()
        if j != {'sira': 0}:
            raise ValueError('ilk cevap: %r' % j)
        bekle_seri(r'airblade: ozellikler fener kapali, sessiz acik, rahatsiz yok', 1, 10)

    def komut(i):
        def f():
            if i == 2:
                bekle_seri(r'airblade: bekleyen istegin yerine geciyor', 1, 40)
            ad, ac, sonuc, sira = OZELLIK_PLANI[i]
            bitis = time.time() + 40
            while True:
                j = yokla()
                if j['sira']:
                    break
                if time.time() > bitis:
                    raise TimeoutError('komut gelmedi')
                time.sleep(0.5)
            if j != {'sira': sira, 'ad': ad, 'ac': ac}:
                raise ValueError('komut: %r' % j)
            if sonuc == 'tamam':
                d['durum'][ad] = '1' if ac else '0'
            d['onay'] = '&sira=%d&sonuc=%s' % (sira, sonuc)
            j = yokla()
            if j != {'sira': 0}:
                raise ValueError('onaydan sonra: %r' % j)
            olay = {'tamam': ad + (' acildi' if ac else ' kapandi'), 'olmadi': ad + (' acilamadi' if ac else ' kapatilamadi'), 'reddetti': ad + ' istegi reddedildi'}[sonuc]
            bekle_seri(r'airblade: ' + olay, 1, 10)
        return f

    def eski():
        d['onay'] = '&sira=1&sonuc=tamam'
        if yokla() != {'sira': 0}:
            raise ValueError('eski onay cevabi')
        bekle_seri(r'airblade: ozellik eski onay', 1, 10)

    def rapor(g, beklenen, icerik=None, cerez=True, koken='dogru'):
        def f():
            kod, alan, h = o.istek('POST', '/ozellik', g.encode(), cerez=d['c'] if cerez else None, koken=koken)
            kod_bekle(kod, alan, h, beklenen, icerik)
        return f

    dene('o1 esleme', esle)
    dene('o2 cihaz', cihaz)
    dene('o3 ilk rapor', ilk)
    dene('o4 fener ac, tamam', komut(0))
    dene('o5 sessiz kapat, olmadi', komut(1))
    dene('o6 yerine gecen istek, reddetti', komut(2))
    dene('o7 eski onay', eski)
    dene('o8 bozuk rapor', rapor('fener=1', 400, 'Özellik raporu geçersiz'))
    dene('o9 GET /ozellik', lambda: kod_bekle(*o.istek('GET', '/ozellik', cerez=d['c']), 405))
    dene('o10 eslenmeden', rapor('fener=0&sessiz=0&rahatsiz=0', 401, cerez=False))
    dene('o11 kokensiz', rapor('fener=0&sessiz=0&rahatsiz=0', 403, koken=None))
    dene('o12 son durum', lambda: bekle_seri(r'airblade: ozellikler fener acik, sessiz acik, rahatsiz yok', 2, 60))


def main():
    o = Oturum()
    try:
        o.iz = bekle_seri(r'airblade: parmak izi ([0-9A-F:]{95})', 1, 90)[-1]
        bekle_seri(r'airblade: 8443 dinleniyor', 1, 10)
        if KIP != 'pano':
            {'aktarim1': aktarim1, 'aktarim2': aktarim2, 'ozellik': ozellik}[KIP](o)
            bekle_seri(r'airblade: bitti', 1, 30)
            raise StopIteration
        ilk_tur(o)
        bekle_seri(r'airblade: bitti', 1, 30)
        o.iz = bekle_seri(r'airblade: parmak izi ([0-9A-F:]{95})', 2, 120)[-1]
        bekle_seri(r'airblade: 8443 dinleniyor', 2, 10)
        ikinci_tur(o)
    except StopIteration:
        pass
    except Exception as h:
        yaz('HATA: akis: %r' % h)
    yaz('istemci: %d/%d tamam' % (BASARI, TOPLAM))


main()
