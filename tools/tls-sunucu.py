# Konuktaki https istemcisinin baglandigi host sunucusu (QEMU kullanici aginda 10.0.2.2).
# Baglantilar KIPLER sirasiyla karsilanir: ilk dordu OpenSSL (Python ssl), gerisi cryptography ile
# yazilmis ham TLS 1.3 sunucusudur; ham sunucu bilerek bozuk ServerHello, imza, Finished, uzanti,
# sertifika ve kayit parcalari gonderir, istemcinin hangi uyariyla kapattigini denetler.
# Anahtar ve sertifikalar belirlenimcidir: parmak izleri senaryoya sabit yazilabilir.
# Kullanim: python tls-sunucu.py <port> <gunluk>   |   python tls-sunucu.py iz
import datetime, hashlib, hmac, os, random, socket, ssl, struct, sys, tempfile, time, traceback
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, rsa
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

N = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551
U = datetime.timezone.utc
HRR = bytes.fromhex('CF21AD74E59A6111BE1D8C021E65B891C2A211167ABB8C5E079E09E2C8A8339C')


def anahtar(tohum):
    return ec.derive_private_key(int.from_bytes(hashlib.sha256(tohum).digest(), 'big') % (N - 1) + 1, ec.SECP256R1())


def sertifika(k, imzalayan, bas, son):
    ad = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, 'raiden.test')])
    b = (x509.CertificateBuilder().subject_name(ad).issuer_name(ad).public_key(k.public_key()).serial_number(0x5241494445)
         .not_valid_before(datetime.datetime(*bas, tzinfo=U)).not_valid_after(datetime.datetime(*son, tzinfo=U))
         .add_extension(x509.SubjectAlternativeName([x509.DNSName('raiden.test')]), critical=False))
    if isinstance(imzalayan, ec.EllipticCurvePrivateKey):
        return b.sign(imzalayan, hashes.SHA256(), ecdsa_deterministic=True)
    return b.sign(imzalayan, hashes.SHA256())


K1 = anahtar(b'raiden-tls-sinama-1')
S1 = sertifika(K1, K1, (2026, 1, 1), (2036, 12, 31, 23, 59, 59))
S2 = sertifika(K1, K1, (2020, 1, 1), (2021, 1, 1))


def der(c):
    return c.public_bytes(serialization.Encoding.DER)


def iz(c):
    return hashlib.sha256(der(c)).hexdigest()


BUYUK = ''.join('satir %05d %s\n' % (i, 'x' * 48) for i in range(1000)) + 'SON-SATIR\n'

if sys.argv[1] == 'iz':
    print(iz(S1))
    print(iz(S2))
    print(len('HTTP/1.0 200 OK\r\nContent-Length: %d\r\n\r\n' % len(BUYUK)) + len(BUYUK))
    sys.exit(0)

PORT = int(sys.argv[1])
GUNLUK = open(sys.argv[2], 'w', encoding='utf-8', buffering=1)
R = rsa.generate_private_key(public_exponent=65537, key_size=2048)
S3 = sertifika(R, R, (2026, 1, 1), (2036, 12, 31, 23, 59, 59))


def yaz(s):
    GUNLUK.write(s + '\n')


def etiket(sir, et, baglam, boy):
    bilgi = struct.pack('>H', boy) + bytes([6 + len(et)]) + b'tls13 ' + et.encode() + bytes([len(baglam)]) + baglam
    cikti, t, i = b'', b'', 1
    while len(cikti) < boy:
        t = hmac.new(sir, t + bilgi + bytes([i]), hashlib.sha256).digest()
        cikti += t
        i += 1
    return cikti[:boy]


def cikar(tuz, girdi):
    return hmac.new(tuz, girdi, hashlib.sha256).digest()


def oz(*m):
    return hashlib.sha256(b''.join(m)).digest()


def uz(t, v):
    return struct.pack('>HH', t, len(v)) + v


def el(t, govde):
    return bytes([t]) + len(govde).to_bytes(3, 'big') + govde


def u24(n):
    return n.to_bytes(3, 'big')


class Yon:
    def __init__(s, sir):
        s.sir = sir
        s.kur()

    def kur(s):
        s.a = ChaCha20Poly1305(etiket(s.sir, 'key', b'', 32))
        s.iv = etiket(s.sir, 'iv', b'', 12)
        s.sira = 0

    def guncelle(s):
        s.sir = etiket(s.sir, 'traffic upd', b'', 32)
        s.kur()

    def nonce(s):
        return bytes(a ^ b for a, b in zip(s.iv, s.sira.to_bytes(12, 'big')))

    def muhurle(s, tip, veri, dolgu=0):
        ic = veri + bytes([tip]) + b'\0' * dolgu
        bas = struct.pack('>BHH', 23, 0x0303, len(ic) + 16)
        k = s.a.encrypt(s.nonce(), ic, bas)
        s.sira += 1
        return bas + k

    def ac(s, bas, govde):
        ic = s.a.decrypt(s.nonce(), govde, bas).rstrip(b'\0')
        s.sira += 1
        return ic[-1], ic[:-1]


class Ham:
    def __init__(s, c):
        s.c = c
        s.tampon = b''
        s.el = b''

    def al(s, n):
        while len(s.tampon) < n:
            d = s.c.recv(65536)
            if not d:
                raise EOFError('istemci kapatti')
            s.tampon += d
        r, s.tampon = s.tampon[:n], s.tampon[n:]
        return r

    def kayit(s):
        bas = s.al(5)
        return bas, s.al(struct.unpack('>H', bas[3:5])[0])

    def yolla(s, b, parca=0):
        if not parca:
            s.c.sendall(b)
            return
        for i in range(0, len(b), parca):
            s.c.sendall(b[i:i + parca])
            time.sleep(0.003)

    def acik(s, tip, veri):
        return struct.pack('>BHH', tip, 0x0303, len(veri)) + veri

    def mesaj(s, yon):
        while True:
            if len(s.el) >= 4:
                n = int.from_bytes(s.el[1:4], 'big')
                if len(s.el) >= 4 + n:
                    m, s.el = s.el[:4 + n], s.el[4 + n:]
                    return m
            bas, govde = s.kayit()
            if bas[0] == 20:
                continue
            if bas[0] == 22 and yon is None:
                s.el += govde
                continue
            assert bas[0] == 23 and yon is not None, 'beklenmedik kayit %d' % bas[0]
            tip, ic = yon.ac(bas, govde)
            assert tip == 22, 'el sikisma yerine tip %d (%r)' % (tip, ic[:4])
            s.el += ic

    def uyari(s, yon):
        while True:
            bas, govde = s.kayit()
            if bas[0] == 20:
                continue
            if bas[0] == 21:
                return govde[1]
            assert bas[0] == 23 and yon is not None, 'uyari yerine kayit %d' % bas[0]
            tip, ic = yon.ac(bas, govde)
            if tip == 21:
                return ic[1]


def merhaba_coz(m):
    assert m[0] == 1 and m[4:6] == b'\x03\x03'
    i = 38
    sid = m[i + 1:i + 1 + m[i]]
    i += 1 + m[i]
    pl = struct.unpack('>H', m[i:i + 2])[0]
    paketler = [struct.unpack('>H', m[i + 2 + k:i + 4 + k])[0] for k in range(0, pl, 2)]
    i += 2 + pl
    assert m[i:i + 2] == b'\x01\x00'
    i += 2
    ub = struct.unpack('>H', m[i:i + 2])[0]
    i += 2
    assert i + ub == len(m)
    uzantilar = {}
    while i < len(m):
        t, b = struct.unpack('>HH', m[i:i + 4])
        assert t not in uzantilar
        uzantilar[t] = m[i + 4:i + 4 + b]
        i += 4 + b
    assert paketler == [0x1303], paketler
    assert uzantilar[0x0A] == b'\x00\x02\x00\x1d' and uzantilar[0x0D] == b'\x00\x02\x04\x03' and uzantilar[0x2B] == b'\x02\x03\x04'
    ks = uzantilar[0x33]
    assert ks[:6] == b'\x00\x24\x00\x1d\x00\x20' and len(ks) == 38
    sni = None
    if 0 in uzantilar:
        e = uzantilar[0]
        assert e[2] == 0 and struct.unpack('>H', e[:2])[0] == len(e) - 2 and struct.unpack('>H', e[3:5])[0] == len(e) - 5
        sni = e[5:].decode()
    assert set(uzantilar) <= {0, 0x0A, 0x0D, 0x2B, 0x33}, sorted(uzantilar)
    return sid, ks[6:], sni


BEKLENEN_UYARI = {'imza_bozuk': 51, 'bitti_bozuk': 51, 'hrr': 40, 'paket': 47, 'surum_yok': 70, 'sid': 47, 'nokta': 47,
                  'uzanti': 110, 'sira': 10, 'veri_bas': 10, 'rsa': 43, 'sure': 45, 'sh_artik': 10, 'bitti_artik': 10, 'sert_uzanti': 110, 'istek_imzasiz': 109}


def bilet():
    return el(4, struct.pack('>IIB', 300, 7, 4) + b'n0n0' + struct.pack('>H', 6) + b'bilet1' + struct.pack('>H', 0))


def ham_hizmet(c, kip):
    b = Ham(c)
    ch = b.mesaj(None)
    sid, pay, sni = merhaba_coz(ch)
    yaz('  merhaba: sni=%s' % sni)
    if kip == 'hrr':
        ext = uz(0x2B, b'\x03\x04') + uz(0x33, b'\x00\x17')
        b.yolla(b.acik(22, el(2, b'\x03\x03' + HRR + bytes([len(sid)]) + sid + b'\x13\x03\x00' + struct.pack('>H', len(ext)) + ext)))
        return b.uyari(None)
    eg = X25519PrivateKey.generate()
    acik = eg.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
    ortak = eg.exchange(X25519PublicKey.from_public_bytes(pay))
    ext = b'' if kip == 'surum_yok' else uz(0x2B, b'\x03\x04')
    ext += uz(0x33, b'\x00\x1d\x00\x20' + (bytes(32) if kip == 'nokta' else acik))
    eko = bytes(32) if kip == 'sid' else sid
    sh = el(2, b'\x03\x03' + os.urandom(32) + bytes([len(eko)]) + eko + (b'\x13\x01' if kip == 'paket' else b'\x13\x03') + b'\x00' +
            struct.pack('>H', len(ext)) + ext)
    if kip in ('paket', 'surum_yok', 'sid', 'nokta'):
        b.yolla(b.acik(22, sh))
        return b.uyari(None)
    dokum = ch + sh
    erken = cikar(bytes(32), bytes(32))
    hs = cikar(etiket(erken, 'derived', oz(), 32), ortak)
    c_hs, s_hs = etiket(hs, 'c hs traffic', oz(dokum), 32), etiket(hs, 's hs traffic', oz(dokum), 32)
    ana = cikar(etiket(hs, 'derived', oz(), 32), bytes(32))
    yazan, okuyan = Yon(s_hs), Yon(c_hs)
    if kip == 'parcali':
        b.yolla(b.acik(22, sh), 1)
    elif kip == 'sh_artik':
        b.yolla(b.acik(22, sh + el(8, bytes(2))))
        return b.uyari(None)
    else:
        b.yolla(b.acik(22, sh) + b.acik(20, b'\x01'))
    ee_ext = uz(0x10, b'\x00\x09\x08http/1.1') if kip == 'uzanti' else b''
    if sni:
        ee_ext += uz(0, b'')
    ee = el(8, struct.pack('>H', len(ee_ext)) + ee_ext)
    cr = el(13, b'\x05ABCDE' + struct.pack('>H', 8) + uz(0x0D, b'\x00\x02\x04\x03')) if kip == 'istek' else b''
    if kip == 'istek_imzasiz':
        cr = el(13, b'\x05ABCDE' + struct.pack('>H', 0))
    sd = der(S3 if kip == 'rsa' else S2 if kip == 'sure' else S1)
    eb = uz(5, b'') if kip == 'sert_uzanti' else b''
    sert = el(11, b'\x00' + u24(3 + len(sd) + 2 + len(eb)) + u24(len(sd)) + sd + struct.pack('>H', len(eb)) + eb)
    icerik = b' ' * 64 + b'TLS 1.3, server CertificateVerify\x00' + oz(dokum, ee, cr, sert)
    if kip == 'imza_bozuk':
        icerik = icerik[:-1] + bytes([icerik[-1] ^ 1])
    imza = K1.sign(icerik, ec.ECDSA(hashes.SHA256()))
    cv = el(15, struct.pack('>HH', 0x0403, len(imza)) + imza)
    fin = el(20, hmac.new(etiket(s_hs, 'finished', b'', 32), oz(dokum, ee, cr, sert, cv), hashlib.sha256).digest())
    if kip == 'bitti_bozuk':
        fin = fin[:-1] + bytes([fin[-1] ^ 0x80])
    if kip == 'sira':
        b.yolla(yazan.muhurle(22, sert + ee + cr + cv + fin))
        return b.uyari(okuyan)
    if kip == 'veri_bas':
        b.yolla(yazan.muhurle(22, ee) + yazan.muhurle(23, b'erken veri'))
        return b.uyari(okuyan)
    ucus = ee + cr + sert + cv + fin
    if kip == 'bitti_artik':
        ucus += bilet()
    if kip == 'parcali':
        rnd = random.Random(7)
        i = 0
        while i < len(ucus):
            k = rnd.randint(1, 90)
            b.yolla(yazan.muhurle(22, ucus[i:i + k], dolgu=rnd.randint(0, 40)), 7)
            i += k
    else:
        b.yolla(yazan.muhurle(22, ucus))
    if kip in BEKLENEN_UYARI:
        return b.uyari(okuyan)
    dokum += ucus
    c_ap, s_ap = etiket(ana, 'c ap traffic', oz(dokum), 32), etiket(ana, 's ap traffic', oz(dokum), 32)
    if kip == 'istek':
        m = b.mesaj(okuyan)
        assert m == el(11, b'\x05ABCDE\x00\x00\x00'), 'istemci sertifikasi %r' % m
        dokum += m
    m = b.mesaj(okuyan)
    assert m == el(20, hmac.new(etiket(c_hs, 'finished', b'', 32), oz(dokum), hashlib.sha256).digest()), 'istemci Finished tutmadi'
    assert not b.el
    yaz('  istemci Finished dogru')
    yazan, okuyan = Yon(s_ap), Yon(c_ap)
    istek = b''
    while b'\r\n\r\n' not in istek:
        bas, govde = b.kayit()
        tip, ic = okuyan.ac(bas, govde)
        assert tip == 23, 'istek yerine tip %d' % tip
        istek += ic
    satir = istek.split(b'\r\n')[0].decode()
    host = [h for h in istek.split(b'\r\n') if h.startswith(b'Host: ')][0].decode()
    yaz('  istek: %s | %s' % (satir, host))
    govde = ('RAIDEN-HAM %s: %s | %s\n' % (kip, satir, host)).encode()
    cevap = b'HTTP/1.0 200 OK\r\n\r\n' + govde
    if kip == 'normal':
        b.yolla(yazan.muhurle(22, bilet() + bilet()) + yazan.muhurle(22, bilet()[:5]) + yazan.muhurle(22, bilet()[5:]))
        b.yolla(yazan.muhurle(23, cevap[:10]) + yazan.muhurle(23, cevap[10:], dolgu=100) + yazan.muhurle(21, b'\x01\x00'))
    elif kip == 'parcali':
        b.yolla(yazan.muhurle(23, cevap, dolgu=33) + yazan.muhurle(21, b'\x01\x00'), 1)
    elif kip == 'guncelle':
        b.yolla(yazan.muhurle(23, cevap[:20]) + yazan.muhurle(22, el(24, b'\x01')))
        yazan.guncelle()
        bas, gelen = b.kayit()
        tip, ic = okuyan.ac(bas, gelen)
        assert tip == 22 and ic == el(24, b'\x00'), 'istemci KeyUpdate yollamadi: %d %r' % (tip, ic)
        okuyan.guncelle()
        yaz('  istemci KeyUpdate yolladi')
        b.yolla(yazan.muhurle(23, cevap[20:]) + yazan.muhurle(22, el(24, b'\x00')))
        yazan.guncelle()
        b.yolla(yazan.muhurle(23, b'GUNCEL-SON\n') + yazan.muhurle(21, b'\x01\x00'))
    elif kip == 'kesik':
        b.yolla(yazan.muhurle(23, cevap + b'YARIM'))
        time.sleep(0.3)
        return 'kesildi'
    elif kip == 'uyari':
        b.yolla(yazan.muhurle(23, cevap) + yazan.muhurle(21, b'\x02\x50'))
        return 'uyari yollandi'
    else:
        b.yolla(yazan.muhurle(23, cevap) + yazan.muhurle(21, b'\x01\x00'))
    return b.uyari(okuyan)


def ossl_hizmet(c, kip, baglam):
    goren = {}
    baglam.sni_callback = lambda s, ad, b: goren.__setitem__('sni', ad)
    try:
        t = baglam.wrap_socket(c, server_side=True)
    except ssl.SSLError as e:
        return 'ossl reddedildi: %s' % e.reason
    yaz('  ossl: %s %s sni=%s' % (t.version(), t.cipher()[0], goren.get('sni')))
    istek = b''
    while b'\r\n\r\n' not in istek:
        d = t.recv(4096)
        if not d:
            return 'istek gelmedi'
        istek += d
    satir = istek.split(b'\r\n')[0].decode()
    host = [h for h in istek.split(b'\r\n') if h.startswith(b'Host: ')][0].decode()
    yaz('  istek: %s | %s' % (satir, host))
    if kip == 'ossl_buyuk':
        t.sendall(('HTTP/1.0 200 OK\r\nContent-Length: %d\r\n\r\n' % len(BUYUK)).encode() + BUYUK.encode())
    else:
        t.sendall(('HTTP/1.0 200 OK\r\n\r\nRAIDEN-OSSL: %s | %s | sni %s\n' % (satir, host, goren.get('sni'))).encode())
    t.unwrap()
    return 'tamam'


KIPLER = [('ossl', 'tamam'), ('ossl_izsiz', 'ossl reddedildi: TLSV1_ALERT_UNKNOWN_CA'), ('ossl_yanlis', 'ossl reddedildi: TLSV1_ALERT_UNKNOWN_CA'),
          ('ossl_buyuk', 'tamam'), ('normal', 0), ('parcali', 0), ('guncelle', 0), ('istek', 0)] + \
         [(k, v) for k, v in BEKLENEN_UYARI.items()] + [('kesik', 'kesildi'), ('uyari', 'uyari yollandi')]


def ana():
    gecici = tempfile.mkdtemp()
    sp, kp = os.path.join(gecici, 's.pem'), os.path.join(gecici, 'k.pem')
    open(sp, 'wb').write(S1.public_bytes(serialization.Encoding.PEM))
    open(kp, 'wb').write(K1.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    baglam = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    baglam.minimum_version = ssl.TLSVersion.TLSv1_3
    baglam.load_cert_chain(sp, kp)
    os.remove(kp)
    d = socket.socket()
    d.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    d.bind(('127.0.0.1', PORT))
    d.listen(4)
    d.settimeout(240)
    tamam = 0
    for no, (kip, beklenen) in enumerate(KIPLER, 1):
        try:
            c, _ = d.accept()
        except socket.timeout:
            yaz('HATA baglanti %d (%s) gelmedi' % (no, kip))
            break
        c.settimeout(20)
        try:
            sonuc = ossl_hizmet(c, kip, baglam) if kip.startswith('ossl') else ham_hizmet(c, kip)
        except Exception as e:
            sonuc = 'istisna %s: %s' % (type(e).__name__, e)
            traceback.print_exc(file=GUNLUK)
        finally:
            c.close()
        iyi = sonuc == beklenen
        tamam += iyi
        yaz('%s baglanti %d %s: %s' % ('tamam' if iyi else 'HATA', no, kip, 'uyari %d' % sonuc if isinstance(sonuc, int) else sonuc))
    yaz('sunucu: %d/%d tamam' % (tamam, len(KIPLER)))


ana()
