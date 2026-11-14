# Konuktaki tls_sinama'ya QEMU hostfwd uzerinden baglanan istemci.
# Sirayla: 10 elle kurulmus bozuk/eksik ClientHello (uyari beklenir), cryptography ile
# yazilmis ham TLS 1.3 istemcisi (yanlis Finished, sonra KeyUpdate), OpenSSL (ssl) ile iki
# baglanti; ikincisi sertifikayi guven kaynagi yapip OpenSSL'e dogrulatir.
# Ilk baglanti konuk dinlemeye baslayana dek bekler; QEMU SYN'i yinelemeyi surdurdugu icin erken
# birakilan bir baglanti sonradan sunucuya ulasip sirayi kaydirabilir, o yuzden yarida birakilmaz.
# Kullanim: python tls-istemci.py <port> <gunluk>
import hashlib, hmac, os, socket, ssl, struct, sys, time, traceback
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

PORT = int(sys.argv[1])
GUNLUK = open(sys.argv[2], 'w', encoding='utf-8', buffering=1)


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


def uzanti(t, v):
    return struct.pack('>HH', t, len(v)) + v


def liste16(xs):
    return struct.pack('>H', 2 * len(xs)) + b''.join(struct.pack('>H', x) for x in xs)


def merhaba(paketler=(0x1303,), surum=True, paylasim=None, oturum=b'', imza=(0x0403, 0x0804), sikistirma=b'\x01\x00', cift=False, artik=b''):
    uz = b''
    if surum:
        uz += uzanti(0x2B, b'\x02\x03\x04')
    uz += uzanti(0x0A, liste16([0x1D, 0x17]))
    if imza:
        uz += uzanti(0x0D, liste16(list(imza)))
    ks = struct.pack('>HH', 0x1D, 32) + (paylasim or os.urandom(32))
    ks = ks + ks if cift else ks
    uz += uzanti(0x33, struct.pack('>H', len(ks)) + ks)
    govde = (b'\x03\x03' + os.urandom(32) + bytes([len(oturum)]) + oturum + liste16(paketler) + sikistirma +
             struct.pack('>H', len(uz)) + uz + artik)
    return b'\x01' + len(govde).to_bytes(3, 'big') + govde


def kayit(tip, veri, surum=b'\x03\x03'):
    return bytes([tip]) + surum + struct.pack('>H', len(veri)) + veri


class Akis:
    def __init__(self, s):
        self.s = s
        self.t = b''

    def al(self, n):
        while len(self.t) < n:
            d = self.s.recv(4096)
            if not d:
                raise EOFError('baglanti kapandi')
            self.t += d
        r, self.t = self.t[:n], self.t[n:]
        return r

    def kayit(self):
        bas = self.al(5)
        return bas, self.al(int.from_bytes(bas[3:5], 'big'))


class Yon:
    def __init__(self, sir):
        self.sir = sir
        self.kur()

    def kur(self):
        self.aead = ChaCha20Poly1305(etiket(self.sir, 'key', b'', 32))
        self.iv = etiket(self.sir, 'iv', b'', 12)
        self.sira = 0

    def nonce(self):
        n = bytes(a ^ b for a, b in zip(self.iv, b'\x00' * 4 + struct.pack('>Q', self.sira)))
        self.sira += 1
        return n

    def muhurle(self, tip, veri):
        ic = veri + bytes([tip])
        bas = b'\x17\x03\x03' + struct.pack('>H', len(ic) + 16)
        return bas + self.aead.encrypt(self.nonce(), ic, bas)

    def ac(self, bas, govde):
        assert bas[0] == 23, 'sifreli kayit bekleniyordu: %r' % bas
        ic = self.aead.decrypt(self.nonce(), govde, bas).rstrip(b'\x00')
        return ic[-1], ic[:-1]

    def guncelle(self):
        self.sir = etiket(self.sir, 'traffic upd', b'', 32)
        self.kur()


def sertifika_denetle(der):
    x = x509.load_der_x509_certificate(der)
    x.public_key().verify(x.signature, x.tbs_certificate_bytes, ec.ECDSA(hashes.SHA256()))
    assert x.subject.get_attributes_for_oid(NameOID.COMMON_NAME)[0].value == 'airblade'
    assert x.subject == x.issuer
    san = x.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    assert san.get_values_for_type(x509.DNSName) == ['airblade']
    return hashlib.sha256(der).hexdigest()


def baglan(sure=15):
    return socket.create_connection(('127.0.0.1', PORT), timeout=sure)


def uyari_bekle(gonderilen, kod, ilk=False):
    bitis = time.time() + 120
    while True:
        try:
            with baglan(max(1, bitis - time.time()) if ilk else 15) as s:
                s.sendall(gonderilen)
                bas, govde = Akis(s).kayit()
        except (EOFError, OSError) as e:
            if ilk and time.time() < bitis:
                yaz('yeniden: %s %s' % (type(e).__name__, e))
                time.sleep(0.5)
                continue
            raise
        assert bas[:3] == b'\x15\x03\x03' and govde == bytes([2, kod]), (bas, govde)
        return


def ham_el_sikis(s, bozuk=False):
    gizli = X25519PrivateKey.generate()
    oturum = os.urandom(32)
    ch = merhaba(paketler=(0x1301, 0x1303), paylasim=gizli.public_key().public_bytes_raw(), oturum=oturum)
    s.sendall(kayit(22, ch, b'\x03\x01'))
    a = Akis(s)
    bas, sh = a.kayit()
    assert bas[0] == 22 and sh[0] == 2 and sh[4:6] == b'\x03\x03'
    i = 38
    assert sh[i + 1:i + 1 + sh[i]] == oturum
    i += 1 + sh[i]
    assert sh[i:i + 3] == b'\x13\x03\x00'
    i += 5
    uz = {}
    while i < len(sh):
        t, b = struct.unpack('>HH', sh[i:i + 4])
        uz[t] = sh[i + 4:i + 4 + b]
        i += 4 + b
    assert uz[0x2B] == b'\x03\x04' and uz[0x33][:4] == b'\x00\x1d\x00\x20'
    ortak = gizli.exchange(X25519PublicKey.from_public_bytes(uz[0x33][4:]))
    sifir = b'\x00' * 32
    sir = cikar(sifir, sifir)
    sir = cikar(etiket(sir, 'derived', oz(), 32), ortak)
    c_hs = etiket(sir, 'c hs traffic', oz(ch, sh), 32)
    s_hs = etiket(sir, 's hs traffic', oz(ch, sh), 32)
    ana = cikar(etiket(sir, 'derived', oz(), 32), sifir)
    bas, govde = a.kayit()
    assert bas[0] == 20 and govde == b'\x01', 'uyumluluk CCS gelmedi'
    oku, el, mesajlar = Yon(s_hs), b'', []
    while not mesajlar or mesajlar[-1][0] != 20:
        tip, d = oku.ac(*a.kayit())
        assert tip == 22
        el += d
        while len(el) >= 4 and len(el) >= 4 + int.from_bytes(el[1:4], 'big'):
            n = 4 + int.from_bytes(el[1:4], 'big')
            mesajlar.append(el[:n])
            el = el[n:]
    ee, ce, cv, fin = mesajlar
    assert [ee[0], ce[0], cv[0], fin[0]] == [8, 11, 15, 20] and ee == b'\x08\x00\x00\x02\x00\x00' and not el
    assert ce[4] == 0 and int.from_bytes(ce[5:8], 'big') == len(ce) - 8
    der = ce[11:11 + int.from_bytes(ce[8:11], 'big')]
    assert ce[11 + len(der):] == b'\x00\x00'
    iz = sertifika_denetle(der)
    assert cv[4:6] == b'\x04\x03' and int.from_bytes(cv[6:8], 'big') == len(cv) - 8
    icerik = b' ' * 64 + b'TLS 1.3, server CertificateVerify\x00' + oz(ch, sh, ee, ce)
    x509.load_der_x509_certificate(der).public_key().verify(cv[8:], icerik, ec.ECDSA(hashes.SHA256()))
    beklenen = hmac.new(etiket(s_hs, 'finished', b'', 32), oz(ch, sh, ee, ce, cv), hashlib.sha256).digest()
    assert fin == b'\x14\x00\x00\x20' + beklenen, 'sunucu Finished yanlis'
    dokum = oz(ch, sh, ee, ce, cv, fin)
    c_ap, s_ap = etiket(ana, 'c ap traffic', dokum, 32), etiket(ana, 's ap traffic', dokum, 32)
    bitti = bytearray(hmac.new(etiket(c_hs, 'finished', b'', 32), dokum, hashlib.sha256).digest())
    if bozuk:
        bitti[7] ^= 0x40
    s.sendall(kayit(20, b'\x01') + Yon(c_hs).muhurle(22, b'\x14\x00\x00\x20' + bytes(bitti)))
    return a, Yon(c_ap), Yon(s_ap), iz


def ham_satir(a, oku):
    while True:
        tip, d = oku.ac(*a.kayit())
        if tip == 22 and d == b'\x18\x00\x00\x01\x00':
            oku.guncelle()
            continue
        assert tip == 23, (tip, d)
        return d


def ham_yanlis_bitti():
    with baglan() as s:
        a, yaz_, oku, _ = ham_el_sikis(s, bozuk=True)
        tip, d = oku.ac(*a.kayit())
        assert (tip, d) == (21, b'\x02\x33'), (tip, d)


def ham_guncelleme():
    with baglan() as s:
        a, gonder, oku, _ = ham_el_sikis(s)
        s.sendall(gonder.muhurle(23, b'MERHABA-HAM\n'))
        assert ham_satir(a, oku) == b'RAIDEN-TLS:MERHABA-HAM\n'
        s.sendall(gonder.muhurle(22, b'\x18\x00\x00\x01\x01'))
        gonder.guncelle()
        s.sendall(gonder.muhurle(23, b'SON'))
        s.sendall(gonder.muhurle(23, b'RA\n'))
        assert ham_satir(a, oku) == b'RAIDEN-TLS:SONRA\n'
        assert oku.sira == 1, 'sunucu KeyUpdate gondermedi'
        s.sendall(gonder.muhurle(21, b'\x01\x00'))
        assert oku.ac(*a.kayit()) == (21, b'\x01\x00')
        assert s.recv(1) == b''


def satir(t):
    b = b''
    while not b.endswith(b'\n'):
        d = t.recv(1)
        assert d, 'satir yarim kaldi'
        b += d
    return b[:-1].decode()


def openssl(no, dogrula=None):
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_3
    ctx.check_hostname = False
    if dogrula:
        ctx.load_verify_locations(cadata=dogrula)
        ctx.verify_mode = ssl.CERT_REQUIRED
    else:
        ctx.verify_mode = ssl.CERT_NONE
    with baglan() as ham, ctx.wrap_socket(ham) as t:
        assert t.version() == 'TLSv1.3' and t.cipher()[0] == 'TLS_CHACHA20_POLY1305_SHA256', (t.version(), t.cipher())
        der = t.getpeercert(binary_form=True)
        iz = sertifika_denetle(der)
        t.sendall(b'MERHABA-TLS-%d\n' % no)
        assert satir(t) == 'RAIDEN-TLS:MERHABA-TLS-%d' % no
        t.sendall(('IZ %s\n' % iz).encode())
        assert satir(t) == 'RAIDEN-TLS:IZ ESLESTI'
        t.unwrap()
    return der


DENEMELER = [
    ('uyari 40 (chacha yok)', lambda: uyari_bekle(kayit(22, merhaba(paketler=(0x1301, 0x1302))), 40, ilk=True)),
    ('uyari 70 (tls 1.3 yok)', lambda: uyari_bekle(kayit(22, merhaba(surum=False)), 70)),
    ('uyari 50 (tls degil)', lambda: uyari_bekle(b'GET / HTTP/1.1\r\nHost: airblade\r\n\r\n', 50)),
    ('uyari 109 (imza uzantisi yok)', lambda: uyari_bekle(kayit(22, merhaba(imza=())), 109)),
    ('uyari 40 (ecdsa p256 yok)', lambda: uyari_bekle(kayit(22, merhaba(imza=(0x0804, 0x0503))), 40)),
    ('uyari 50 (kayit tipi 24)', lambda: uyari_bekle(kayit(24, merhaba()), 50)),
    ('uyari 47 (sikistirma)', lambda: uyari_bekle(kayit(22, merhaba(sikistirma=b'\x02\x00\x01')), 47)),
    ('uyari 47 (cift x25519)', lambda: uyari_bekle(kayit(22, merhaba(cift=True)), 47)),
    ('uyari 50 (artik uzanti)', lambda: uyari_bekle(kayit(22, merhaba(artik=b'\xff\x00\x00\x00')), 50)),
    ('uyari 47 (sifir x25519)', lambda: uyari_bekle(kayit(22, merhaba(paylasim=bytes(32))), 47)),
    ('ham yanlis finished', ham_yanlis_bitti),
    ('ham keyupdate', ham_guncelleme),
]
tamam = 0
der = None
for ad, is_ in DENEMELER:
    try:
        is_()
        yaz('tamam: ' + ad)
        tamam += 1
    except Exception:
        yaz('HATA: %s: %s' % (ad, traceback.format_exc().strip().splitlines()[-1]))
for ad, dogrula in (('openssl', False), ('openssl dogrulamali', True)):
    try:
        if dogrula and der is None:
            raise RuntimeError('onceki baglantidan sertifika yok')
        d = openssl(len(DENEMELER) + 1 + int(dogrula), der if dogrula else None)
        der = der or d
        yaz('tamam: ' + ad)
        tamam += 1
    except Exception:
        yaz('HATA: %s: %s' % (ad, traceback.format_exc().strip().splitlines()[-1]))
yaz('istemci: %d/%d tamam' % (tamam, len(DENEMELER) + 2))
