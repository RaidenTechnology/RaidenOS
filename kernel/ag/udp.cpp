#include "udp.hpp"
#include "ag.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../kripto/rastgele.hpp"
#include "../surucu/seri.hpp"

namespace udp {

namespace {

constexpr uint8_t PROTO_UDP = 17;
constexpr uint32_t BASLIK = 8, KUYRUK = 8;
constexpr uint32_t PORT_BAS = 49152, PORT_ADET = 16384;

struct Paket {
    uint16_t boy;
    uint8_t veri[VERI_AZAMI];
};

struct Yuva {
    bool acik;
    uint32_t uzak_ip;
    uint16_t uzak_port, yerel_port;
    uint32_t bas, adet;
    Paket kuyruk[KUYRUK];
};

Yuva yuvalar[YUVA_AZAMI];

uint16_t al16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }

void koy16(uint8_t* p, uint16_t d)
{
    p[0] = static_cast<uint8_t>(d >> 8);
    p[1] = static_cast<uint8_t>(d);
}

bool port_bos(uint16_t port)
{
    for (const Yuva& y : yuvalar) {
        if (y.acik && y.yerel_port == port) return false;
    }
    return true;
}

} // namespace

int ac(uint32_t uzak_ip, uint16_t uzak_port)
{
    cpu::KesmesizBolge bolge;
    for (int t = 0; t < YUVA_AZAMI; t++) {
        Yuva& y = yuvalar[t];
        if (y.acik) continue;
        uint32_t aday = rastgele::u32() % PORT_ADET;
        while (!port_bos(static_cast<uint16_t>(PORT_BAS + aday))) aday = (aday + 1) % PORT_ADET;
        y.acik = true;
        y.uzak_ip = uzak_ip;
        y.uzak_port = uzak_port;
        y.yerel_port = static_cast<uint16_t>(PORT_BAS + aday);
        y.bas = 0;
        y.adet = 0;
        return t;
    }
    return -1;
}

Sonuc gonder(int t, const void* veri, uint32_t boy)
{
    if (t < 0 || t >= YUVA_AZAMI || boy > VERI_AZAMI) return Sonuc::Gecersiz;
    uint32_t ip;
    uint16_t uzak, yerel;
    {
        cpu::KesmesizBolge bolge;
        if (!yuvalar[t].acik) return Sonuc::Gecersiz;
        ip = yuvalar[t].uzak_ip;
        uzak = yuvalar[t].uzak_port;
        yerel = yuvalar[t].yerel_port;
    }
    if (!ag::hazir()) return Sonuc::AgYok;
    if (!ag::adres_coz(ip)) return Sonuc::AdresYok;
    uint8_t k[BASLIK + VERI_AZAMI];
    koy16(k, yerel);
    koy16(k + 2, uzak);
    koy16(k + 4, static_cast<uint16_t>(BASLIK + boy));
    koy16(k + 6, 0);
    const uint8_t* kaynak = static_cast<const uint8_t*>(veri);
    for (uint32_t i = 0; i < boy; i++) k[BASLIK + i] = kaynak[i];
    // Sağlama sıfır çıkarsa FFFF: UDP'de sıfır "hesaplanmadı" demektir (RFC 768).
    const uint16_t saglama = ag::saglama_sozde(ag::bizim_ip(), ip, PROTO_UDP, k, BASLIK + boy);
    koy16(k + 6, saglama ? saglama : 0xFFFF);
    return ag::ip_gonder(ip, PROTO_UDP, k, BASLIK + boy) ? Sonuc::Tamam : Sonuc::AdresYok;
}

bool al(int t, void* hedef, uint32_t boy, uint32_t& gelen)
{
    cpu::KesmesizBolge bolge;
    if (t < 0 || t >= YUVA_AZAMI || !yuvalar[t].acik || !yuvalar[t].adet) return false;
    Yuva& y = yuvalar[t];
    const Paket& p = y.kuyruk[y.bas];
    uint8_t* d = static_cast<uint8_t*>(hedef);
    for (uint32_t i = 0; i < p.boy && i < boy; i++) d[i] = p.veri[i];
    gelen = p.boy;
    y.bas = (y.bas + 1) % KUYRUK;
    y.adet--;
    return true;
}

void kapat(int t)
{
    if (t < 0 || t >= YUVA_AZAMI) return;
    cpu::KesmesizBolge bolge;
    yuvalar[t].acik = false;
    yuvalar[t].adet = 0;
}

void gelen_kesim(uint32_t kaynak, const uint8_t* k, uint32_t n)
{
    if (n < BASLIK) return;
    const uint32_t uzunluk = al16(k + 4);
    if (uzunluk < BASLIK || uzunluk > n || uzunluk - BASLIK > VERI_AZAMI) return;
    if (al16(k + 6) && ag::saglama_sozde(kaynak, ag::bizim_ip(), PROTO_UDP, k, uzunluk)) return;
    const uint16_t uzak = al16(k), yerel = al16(k + 2);
    cpu::KesmesizBolge bolge;
    for (Yuva& y : yuvalar) {
        if (!y.acik || y.yerel_port != yerel || y.uzak_port != uzak || y.uzak_ip != kaynak) continue;
        if (y.adet == KUYRUK) return;
        Paket& p = y.kuyruk[(y.bas + y.adet) % KUYRUK];
        p.boy = static_cast<uint16_t>(uzunluk - BASLIK);
        for (uint32_t i = 0; i < p.boy; i++) p.veri[i] = k[BASLIK + i];
        y.adet++;
        return;
    }
}

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    constexpr uint32_t O_IP = ag::ip_adresi(10, 0, 2, 77);
    constexpr uint16_t O_PORT = 5300;
    static uint8_t k[BASLIK + VERI_AZAMI + 1];
    static uint8_t geri[VERI_AZAMI + 1];
    uint32_t gelen = 0;

    const int t = ac(O_IP, O_PORT), u = ac(O_IP, O_PORT);
    sina(t >= 0 && u >= 0 && t != u, "udp: yuva acilmadi");
    const uint16_t yerel = yuvalar[t].yerel_port;
    sina(yerel >= PORT_BAS && yerel != yuvalar[u].yerel_port, "udp: yerel port yanlis");

    // Sağlamalı kesim kurar, boy ve kaynak değiştirilebilir.
    const auto kur = [&](uint32_t kaynak, uint16_t k_port, uint16_t h_port, uint32_t boy, uint8_t ilk) {
        koy16(k, k_port);
        koy16(k + 2, h_port);
        koy16(k + 4, static_cast<uint16_t>(BASLIK + boy));
        koy16(k + 6, 0);
        for (uint32_t i = 0; i < boy; i++) k[BASLIK + i] = static_cast<uint8_t>(ilk + i);
        const uint16_t s = ag::saglama_sozde(kaynak, ag::bizim_ip(), PROTO_UDP, k, BASLIK + boy);
        koy16(k + 6, s ? s : 0xFFFF);
        return BASLIK + boy;
    };

    sina(!al(t, geri, sizeof geri, gelen), "udp: bos kuyruk paket verdi");

    uint32_t n = kur(O_IP, O_PORT, yerel, 5, 0x41);
    gelen_kesim(O_IP, k, n);
    sina(al(t, geri, sizeof geri, gelen) && gelen == 5 && geri[0] == 0x41 && geri[4] == 0x45, "udp: dogru paket alinmadi");
    sina(!al(u, geri, sizeof geri, gelen), "udp: baska yuvaya dustu");

    // Başka uçtan gelen paket yuvaya ulaşmaz; sağlaması kendi kaynağına göre doğru olsa bile.
    n = kur(ag::ip_adresi(10, 0, 2, 78), O_PORT, yerel, 5, 0x41);
    gelen_kesim(ag::ip_adresi(10, 0, 2, 78), k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: yabanci adres kabul edildi");
    n = kur(O_IP, O_PORT + 1, yerel, 5, 0x41);
    gelen_kesim(O_IP, k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: yabanci port kabul edildi");
    n = kur(O_IP, O_PORT, static_cast<uint16_t>(yerel + 1 == yuvalar[u].yerel_port ? yerel + 2 : yerel + 1), 5, 0x41);
    gelen_kesim(O_IP, k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: yabanci hedef port kabul edildi");

    // Bozuklar: sağlama, kısa başlık, tutarsız uzunluk. Sağlamasız (sıfır) olan geçerlidir.
    n = kur(O_IP, O_PORT, yerel, 5, 0x41);
    k[BASLIK] ^= 1;
    gelen_kesim(O_IP, k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: bozuk saglama kabul edildi");
    n = kur(O_IP, O_PORT, yerel, 5, 0x41);
    gelen_kesim(O_IP, k, BASLIK - 1);
    sina(!al(t, geri, sizeof geri, gelen), "udp: kisa kesim kabul edildi");
    gelen_kesim(O_IP, k, n - 1);
    sina(!al(t, geri, sizeof geri, gelen), "udp: uzunluktan kisa kesim kabul edildi");
    koy16(k + 4, BASLIK - 1);
    koy16(k + 6, 0);
    gelen_kesim(O_IP, k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: baslik altinda uzunluk kabul edildi");
    n = kur(O_IP, O_PORT, yerel, 5, 0x41);
    koy16(k + 6, 0);
    gelen_kesim(O_IP, k, n);
    sina(al(t, geri, sizeof geri, gelen) && gelen == 5, "udp: saglamasiz kesim reddedildi");

    // Boş paket geçerli; küçük tampona sığmayanın boyu yine de doğru bildirilir.
    n = kur(O_IP, O_PORT, yerel, 0, 0);
    gelen_kesim(O_IP, k, n);
    sina(al(t, geri, sizeof geri, gelen) && gelen == 0, "udp: bos paket alinmadi");
    n = kur(O_IP, O_PORT, yerel, 5, 0x41);
    gelen_kesim(O_IP, k, n);
    geri[1] = 0x99;
    sina(al(t, geri, 1, gelen) && gelen == 5 && geri[0] == 0x41 && geri[1] == 0x99, "udp: kisa tampon tasti");

    // En büyük paket sığar, bir fazlası atılır; sıra korunur, kuyruk dolunca yeni gelen atılır.
    n = kur(O_IP, O_PORT, yerel, VERI_AZAMI, 7);
    gelen_kesim(O_IP, k, n);
    sina(al(t, geri, sizeof geri, gelen) && gelen == VERI_AZAMI && geri[VERI_AZAMI - 1] == static_cast<uint8_t>(7 + VERI_AZAMI - 1), "udp: en buyuk paket");
    n = kur(O_IP, O_PORT, yerel, VERI_AZAMI + 1, 7);
    gelen_kesim(O_IP, k, n);
    sina(!al(t, geri, sizeof geri, gelen), "udp: fazla buyuk paket kabul edildi");
    for (uint32_t i = 0; i < KUYRUK + 2; i++) {
        n = kur(O_IP, O_PORT, yerel, 1, static_cast<uint8_t>(0x60 + i));
        gelen_kesim(O_IP, k, n);
    }
    for (uint32_t i = 0; i < KUYRUK; i++) {
        sina(al(t, geri, sizeof geri, gelen) && geri[0] == 0x60 + i, "udp: kuyruk sirasi yanlis");
    }
    sina(!al(t, geri, sizeof geri, gelen), "udp: kuyruk fazla paket tuttu");

    // Kapanan yuva okunmaz, gelen düşer; yeniden açılan eskisini görmez.
    n = kur(O_IP, O_PORT, yerel, 1, 0x70);
    gelen_kesim(O_IP, k, n);
    kapat(t);
    sina(!al(t, geri, sizeof geri, gelen), "udp: kapali yuva okundu");
    sina(gonder(t, geri, 1) == Sonuc::Gecersiz && gonder(-1, geri, 1) == Sonuc::Gecersiz && gonder(YUVA_AZAMI, geri, 1) == Sonuc::Gecersiz, "udp: kapali yuvaya gonderildi");
    const int v = ac(O_IP, O_PORT);
    sina(v == t && !al(v, geri, sizeof geri, gelen), "udp: eski paket kaldi");
    kapat(v);
    kapat(u);

    // Bütün yuvalar dolunca -1; portlar birbirinden farklı.
    int hepsi[YUVA_AZAMI];
    for (int& h : hepsi) {
        h = ac(O_IP, O_PORT);
        sina(h >= 0, "udp: bos yuva bulunamadi");
    }
    sina(ac(O_IP, O_PORT) == -1, "udp: fazla yuva acildi");
    for (int i = 0; i < YUVA_AZAMI; i++) {
        for (int j = i + 1; j < YUVA_AZAMI; j++) {
            sina(yuvalar[hepsi[i]].yerel_port != yuvalar[hepsi[j]].yerel_port, "udp: ayni yerel port");
        }
    }
    for (int h : hepsi) kapat(h);

    // Yerel port tahmin edilmesin: art arda açılan yuvalar sıralı gitmemeli.
    {
        uint32_t sirali = 0;
        for (int i = 0; i < 8; i++) {
            const int a = ac(O_IP, O_PORT);
            const uint16_t pa = yuvalar[a].yerel_port;
            const int b = ac(O_IP, O_PORT);
            if (yuvalar[b].yerel_port == pa + 1) sirali++;
            kapat(a);
            kapat(b);
        }
        sina(sirali < 8, "udp: yerel port tahmin edilebilir");
    }

    seri::yaz("udp oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru.\n");
}

} // namespace udp
