#include "tcp.hpp"
#include "ag.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../kripto/rastgele.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace tcp {

namespace {

constexpr uint8_t PROTO_TCP = 6;
constexpr uint8_t F_FIN = 1, F_SYN = 2, F_RST = 4, F_PSH = 8, F_ACK = 16;
constexpr uint32_t BASLIK = 20, MSS = 1460, MSS_VARSAYILAN = 536, ALIM_BOY = 4096;
constexpr int BAGLANTI_ADET = 12, YOKLAMA_ADET = 32;
constexpr uint32_t BIRIKIM_AZAMI = 2;
constexpr uint32_t SYN_RTO_MS = 1000, VERI_RTO_MS = 500;
constexpr int SYN_DENEME = 3, VERI_DENEME = 5, FIN_DENEME = 3;
constexpr uint32_t PENCERE_BEKLE_MS = 5000, KARSI_FIN_BEKLE_MS = 2000;
enum class Durum : uint8_t { Bos, SynGitti, SynAlindi, Kurulu, FinGitti, KarsiKapatti, SonAck, Bitti, Reddedildi, Koptu };
struct Baglanti {
    volatile Durum durum;
    uint32_t uzak_ip;
    uint16_t uzak_port, yerel_port;
    volatile uint32_t snd_una;
    uint32_t snd_nxt, rcv_nxt;
    volatile uint32_t snd_wnd;
    uint32_t mss;
    bool karsi_fin;
    int8_t dinleyici;
    uint8_t deneme;
    uint32_t yas;
    uint64_t syn_ms;
    uint32_t alim_bas;
    volatile uint32_t alim_dolu;
    uint8_t alim[ALIM_BOY];
};
Baglanti baglantilar[BAGLANTI_ADET];
struct Dinleyici {
    bool dolu;
    uint16_t port;
};
Dinleyici dinleyiciler[DINLEYICI_AZAMI];
uint32_t yas_sayaci = 0;
struct Yoklama {
    bool dolu;
    volatile bool bitti;
    uint16_t port, kaynak;
    uint32_t isn;
    uint64_t son_ms;
    int deneme;
    PortDurumu sonuc;
};
Yoklama yoklamalar[YOKLAMA_ADET];
uint32_t tarama_hedefi = 0;
bool tarama_acik = false;
using Gonderici = bool (*)(uint32_t, uint8_t, const void*, uint32_t);
Gonderici gonderici = ag::ip_gonder;
uint16_t al16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }
uint32_t al32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3];
}
void koy16(uint8_t* p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v >> 8);
    p[1] = static_cast<uint8_t>(v);
}
void koy32(uint8_t* p, uint32_t v)
{
    koy16(p, v >> 16);
    koy16(p + 2, v);
}
bool once(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) < 0; }
uint32_t en_az(uint32_t a, uint32_t b) { return a < b ? a : b; }
uint32_t isn_uret() { return rastgele::u32(); }
uint16_t kaynak_port_al()
{
    for (;;) {
        const uint16_t p = static_cast<uint16_t>(49152 + rastgele::u32() % 16384);
        bool bos = true;
        for (const auto& c : baglantilar)
            if (c.durum != Durum::Bos && c.yerel_port == p) bos = false;
        for (const auto& y : yoklamalar)
            if (y.dolu && y.kaynak == p) bos = false;
        for (const auto& d : dinleyiciler)
            if (d.dolu && d.port == p) bos = false;
        if (bos) return p;
    }
}
bool kesim_gonder(uint32_t uzak_ip, uint16_t yerel, uint16_t uzak, uint32_t seq, uint32_t ack, uint8_t bayrak, uint32_t pencere, const uint8_t* veri, uint32_t n)
{
    uint8_t s[BASLIK + 4 + MSS];
    const uint32_t baslik = bayrak & F_SYN ? BASLIK + 4 : BASLIK;
    if (n > MSS) return false;
    koy16(s, yerel);
    koy16(s + 2, uzak);
    koy32(s + 4, seq);
    koy32(s + 8, ack);
    s[12] = static_cast<uint8_t>(baslik / 4 << 4);
    s[13] = bayrak;
    koy16(s + 14, pencere);
    koy16(s + 16, 0);
    koy16(s + 18, 0);
    if (bayrak & F_SYN) {
        s[20] = 2;
        s[21] = 4;
        koy16(s + 22, MSS);
    }
    for (uint32_t i = 0; i < n; i++) s[baslik + i] = veri[i];
    koy16(s + 16, ag::saglama_sozde(ag::bizim_ip(), uzak_ip, PROTO_TCP, s, baslik + n));
    return gonderici(uzak_ip, PROTO_TCP, s, baslik + n);
}
uint32_t alim_bos(const Baglanti& c) { return ALIM_BOY - c.alim_dolu; }
void ack_gonder(const Baglanti& c)
{
    kesim_gonder(c.uzak_ip, c.yerel_port, c.uzak_port, c.snd_nxt, c.rcv_nxt, F_ACK, alim_bos(c), nullptr, 0);
}
void rst_gonder(const Baglanti& c)
{
    kesim_gonder(c.uzak_ip, c.yerel_port, c.uzak_port, c.snd_nxt, c.rcv_nxt, F_RST | F_ACK, 0, nullptr, 0);
}
void synack_gonder(const Baglanti& c)
{
    kesim_gonder(c.uzak_ip, c.yerel_port, c.uzak_port, c.snd_una, c.rcv_nxt, F_SYN | F_ACK, alim_bos(c), nullptr, 0);
}
uint32_t mss_oku(const uint8_t* s, uint32_t baslik)
{
    for (uint32_t i = BASLIK; i < baslik;) {
        const uint8_t tur = s[i];
        if (tur == 0) break;
        if (tur == 1) {
            i++;
            continue;
        }
        if (i + 1 >= baslik) break;
        const uint32_t boy = s[i + 1];
        if (boy < 2 || i + boy > baslik) break;
        if (tur == 2 && boy == 4) {
            const uint32_t m = al16(s + i + 2);
            return m ? en_az(m, MSS) : MSS_VARSAYILAN;
        }
        i += boy;
    }
    return MSS_VARSAYILAN;
}

struct Kesim {
    uint16_t kaynak_port, hedef_port;
    uint32_t seq, ack, pencere;
    uint8_t bayrak;
    const uint8_t* ham;
    uint32_t baslik;
    const uint8_t* veri;
    uint32_t veri_boy;
};
void baglanti_al(Baglanti& c, const Kesim& g)
{
    if (c.durum == Durum::SynGitti) {
        const bool ack_iyi = (g.bayrak & F_ACK) && g.ack == c.snd_nxt;
        if (g.bayrak & F_RST) {
            if (ack_iyi) c.durum = Durum::Reddedildi;
            return;
        }
        if (!(g.bayrak & F_SYN) || !ack_iyi) return;
        c.rcv_nxt = g.seq + 1;
        c.snd_una = g.ack;
        c.snd_wnd = g.pencere;
        c.mss = mss_oku(g.ham, g.baslik);
        c.durum = Durum::Kurulu;
        ack_gonder(c);
        return;
    }
    if (c.durum == Durum::SynAlindi) {
        if (g.bayrak & F_RST) {
            if (g.seq == c.rcv_nxt) c.durum = Durum::Bos;
            return;
        }
        if (g.bayrak & F_SYN) {
            if (g.seq + 1 == c.rcv_nxt) synack_gonder(c);
            return;
        }
        if (!(g.bayrak & F_ACK)) return;
        if (g.ack != c.snd_nxt) {
            kesim_gonder(c.uzak_ip, c.yerel_port, c.uzak_port, g.ack, 0, F_RST, 0, nullptr, 0);
            return;
        }
        c.snd_una = g.ack;
        c.durum = Durum::Kurulu;
    }
    if (c.durum == Durum::Bitti || c.durum == Durum::Reddedildi || c.durum == Durum::Koptu) {
        if (c.durum == Durum::Bitti && (g.bayrak & F_FIN)) ack_gonder(c);
        return;
    }
    if (g.bayrak & F_RST) {
        if (g.seq == c.rcv_nxt) c.durum = Durum::Koptu;
        return;
    }
    if (g.bayrak & F_SYN) {
        ack_gonder(c);
        return;
    }
    if (!(g.bayrak & F_ACK)) return;
    const uint8_t* veri = g.veri;
    uint32_t boy = g.veri_boy;
    const bool fin = g.bayrak & F_FIN;
    if (once(c.rcv_nxt, g.seq)) {
        ack_gonder(c);
        return;
    }
    const uint32_t eski = c.rcv_nxt - g.seq;
    if (eski > boy || (eski == boy && eski && !fin)) {
        ack_gonder(c);
        return;
    }
    veri += eski;
    boy -= eski;
    if (once(c.snd_nxt, g.ack)) {
        ack_gonder(c);
        return;
    }
    if (once(c.snd_una, g.ack)) c.snd_una = g.ack;
    c.snd_wnd = g.pencere;
    const uint32_t kac = en_az(boy, alim_bos(c));
    uint32_t yaz = (c.alim_bas + c.alim_dolu) % ALIM_BOY;
    for (uint32_t i = 0; i < kac; i++) {
        c.alim[yaz] = veri[i];
        yaz = (yaz + 1) % ALIM_BOY;
    }
    c.alim_dolu = c.alim_dolu + kac;
    c.rcv_nxt += kac;
    if (fin && kac == boy && !c.karsi_fin) {
        c.rcv_nxt++;
        c.karsi_fin = true;
        if (c.durum == Durum::Kurulu) c.durum = Durum::KarsiKapatti;
    }
    const bool hepsi_onayli = c.snd_una == c.snd_nxt;
    if (hepsi_onayli && (c.durum == Durum::SonAck || (c.durum == Durum::FinGitti && c.karsi_fin))) c.durum = Durum::Bitti;
    if (boy || fin) ack_gonder(c);
}
bool yoklama_al(uint32_t kaynak, const Kesim& g)
{
    if (!tarama_acik || kaynak != tarama_hedefi) return false;
    for (auto& y : yoklamalar) {
        if (!y.dolu || y.bitti || y.port != g.kaynak_port || y.kaynak != g.hedef_port) continue;
        if (!(g.bayrak & F_ACK) || g.ack != y.isn + 1) return true;
        if (g.bayrak & F_RST) {
            y.sonuc = PortDurumu::Kapali;
            y.bitti = true;
        } else if (g.bayrak & F_SYN) {
            kesim_gonder(kaynak, y.kaynak, y.port, g.ack, 0, F_RST, 0, nullptr, 0);
            y.sonuc = PortDurumu::Acik;
            y.bitti = true;
        }
        return true;
    }
    return false;
}
bool pasif_ac(uint32_t kaynak, const Kesim& g)
{
    int d = -1;
    for (int i = 0; i < DINLEYICI_AZAMI; i++)
        if (dinleyiciler[i].dolu && dinleyiciler[i].port == g.hedef_port) d = i;
    if (d < 0 || (g.bayrak & (F_SYN | F_ACK | F_RST | F_FIN)) != F_SYN) return false;
    Baglanti* bos = nullptr;
    Baglanti* eski = nullptr;
    uint32_t birikim = 0;
    for (auto& c : baglantilar) {
        if (c.durum == Durum::Bos) {
            if (!bos) bos = &c;
            continue;
        }
        if (c.dinleyici != d) continue;
        birikim++;
        if (c.durum == Durum::SynAlindi && (!eski || c.yas < eski->yas)) eski = &c;
    }
    if (birikim >= BIRIKIM_AZAMI || !bos) {
        if (!eski) return true;
        eski->durum = Durum::Bos;
        bos = eski;
    }
    Baglanti& c = *bos;
    const uint32_t isn = isn_uret();
    c.uzak_ip = kaynak;
    c.uzak_port = g.kaynak_port;
    c.yerel_port = g.hedef_port;
    c.snd_una = isn;
    c.snd_nxt = isn + 1;
    c.rcv_nxt = g.seq + 1;
    c.snd_wnd = g.pencere;
    c.mss = mss_oku(g.ham, g.baslik);
    c.karsi_fin = false;
    c.dinleyici = static_cast<int8_t>(d);
    c.deneme = 1;
    c.yas = ++yas_sayaci;
    c.syn_ms = zaman::ms();
    c.alim_bas = 0;
    c.alim_dolu = 0;
    c.durum = Durum::SynAlindi;
    synack_gonder(c);
    return true;
}
Baglanti* baglanti_bul(uint32_t ip, uint16_t uzak, uint16_t yerel)
{
    for (auto& c : baglantilar)
        if (c.durum != Durum::Bos && c.uzak_ip == ip && c.uzak_port == uzak && c.yerel_port == yerel) return &c;
    return nullptr;
}
Baglanti* baslat(uint32_t ip, uint16_t port)
{
    cpu::KesmesizBolge bolge;
    for (auto& c : baglantilar) {
        if (c.durum != Durum::Bos) continue;
        const uint32_t isn = isn_uret();
        c.uzak_ip = ip;
        c.uzak_port = port;
        c.yerel_port = kaynak_port_al();
        c.snd_una = isn;
        c.snd_nxt = isn + 1;
        c.rcv_nxt = 0;
        c.snd_wnd = 0;
        c.mss = MSS_VARSAYILAN;
        c.karsi_fin = false;
        c.dinleyici = -1;
        c.alim_bas = 0;
        c.alim_dolu = 0;
        c.durum = Durum::SynGitti;
        kesim_gonder(ip, c.yerel_port, port, isn, 0, F_SYN, alim_bos(c), nullptr, 0);
        return &c;
    }
    return nullptr;
}
Baglanti* tanitici(int t)
{
    if (t < 0 || t >= BAGLANTI_ADET || baglantilar[t].durum == Durum::Bos) return nullptr;
    return &baglantilar[t];
}
int32_t oku_hemen(Baglanti& c, uint8_t* hedef, uint32_t boy)
{
    cpu::KesmesizBolge bolge;
    const uint32_t onceki_bos = alim_bos(c);
    const uint32_t kac = en_az(boy, c.alim_dolu);
    for (uint32_t i = 0; i < kac; i++) {
        hedef[i] = c.alim[c.alim_bas];
        c.alim_bas = (c.alim_bas + 1) % ALIM_BOY;
    }
    c.alim_dolu = c.alim_dolu - kac;
    if (kac && onceki_bos < MSS && alim_bos(c) >= MSS && !c.karsi_fin) ack_gonder(c);
    return static_cast<int32_t>(kac);
}

}

Sonuc bagla(uint32_t ip, uint16_t port, int& t)
{
    if (!ag::hazir()) return Sonuc::AgYok;
    if (!ag::adres_coz(ip)) return Sonuc::AdresYok;
    Baglanti* c = baslat(ip, port);
    if (!c) return Sonuc::Dolu;
    uint32_t rto = SYN_RTO_MS;
    for (int deneme = 0; deneme < SYN_DENEME && c->durum == Durum::SynGitti; deneme++) {
        if (deneme) kesim_gonder(ip, c->yerel_port, port, c->snd_una, 0, F_SYN, ALIM_BOY, nullptr, 0);
        const uint64_t bitis = zaman::ms() + rto;
        while (c->durum == Durum::SynGitti && zaman::ms() < bitis) zaman::bekle_ms(1);
        rto *= 2;
    }
    if (c->durum == Durum::Kurulu) {
        t = static_cast<int>(c - baglantilar);
        return Sonuc::Tamam;
    }
    const bool red = c->durum == Durum::Reddedildi;
    c->durum = Durum::Bos;
    return red ? Sonuc::Reddedildi : Sonuc::ZamanAsimi;
}
Sonuc gonder(int t, const void* veri, uint32_t boy)
{
    Baglanti* c = tanitici(t);
    if (!c) return Sonuc::Kapali;
    const auto* p = static_cast<const uint8_t*>(veri);
    while (boy) {
        if (c->durum != Durum::Kurulu && c->durum != Durum::KarsiKapatti) return Sonuc::Kapali;
        const uint64_t pencere_bitis = zaman::ms() + PENCERE_BEKLE_MS;
        while (!c->snd_wnd && zaman::ms() < pencere_bitis) zaman::bekle_ms(5);
        const uint32_t kac = en_az(en_az(boy, c->mss), c->snd_wnd);
        if (!kac) return Sonuc::ZamanAsimi;
        const uint32_t seq = c->snd_nxt;
        {
            cpu::KesmesizBolge bolge;
            c->snd_nxt = seq + kac;
        }
        uint32_t rto = VERI_RTO_MS;
        for (int deneme = 0; deneme < VERI_DENEME && c->snd_una != c->snd_nxt && (c->durum == Durum::Kurulu || c->durum == Durum::KarsiKapatti); deneme++) {
            const uint32_t onayli = c->snd_una - seq;
            kesim_gonder(c->uzak_ip, c->yerel_port, c->uzak_port, c->snd_una, c->rcv_nxt, F_ACK | F_PSH, alim_bos(*c), p + onayli, kac - onayli);
            const uint64_t bitis = zaman::ms() + rto;
            while (c->snd_una != c->snd_nxt && c->durum != Durum::Koptu && zaman::ms() < bitis) zaman::bekle_ms(1);
            rto *= 2;
        }
        if (c->durum == Durum::Koptu) return Sonuc::Kapali;
        if (c->snd_una != c->snd_nxt) {
            rst_gonder(*c);
            c->durum = Durum::Koptu;
            return Sonuc::ZamanAsimi;
        }
        p += kac;
        boy -= kac;
    }
    return Sonuc::Tamam;
}
int32_t oku(int t, void* hedef, uint32_t boy, uint32_t zaman_asimi_ms)
{
    Baglanti* c = tanitici(t);
    if (!c) return OKU_KOPTU;
    const uint64_t bitis = zaman::ms() + zaman_asimi_ms;
    for (;;) {
        const int32_t n = oku_hemen(*c, static_cast<uint8_t*>(hedef), boy);
        if (n) return n;
        if (c->durum == Durum::Koptu) return OKU_KOPTU;
        if (c->karsi_fin) return 0;
        if (zaman::ms() >= bitis) return OKU_ZAMAN_ASIMI;
        zaman::bekle_ms(1);
    }
}
void kapat(int t)
{
    Baglanti* c = tanitici(t);
    if (!c) return;
    if (c->durum == Durum::Kurulu || c->durum == Durum::KarsiKapatti) {
        const uint32_t seq = c->snd_nxt;
        {
            cpu::KesmesizBolge bolge;
            c->snd_nxt = seq + 1;
            c->durum = c->durum == Durum::Kurulu ? Durum::FinGitti : Durum::SonAck;
        }
        uint32_t rto = VERI_RTO_MS;
        for (int deneme = 0; deneme < FIN_DENEME && c->snd_una != c->snd_nxt && c->durum != Durum::Koptu; deneme++) {
            kesim_gonder(c->uzak_ip, c->yerel_port, c->uzak_port, seq, c->rcv_nxt, F_FIN | F_ACK, alim_bos(*c), nullptr, 0);
            const uint64_t bitis = zaman::ms() + rto;
            while (c->snd_una != c->snd_nxt && c->durum != Durum::Koptu && zaman::ms() < bitis) zaman::bekle_ms(1);
            rto *= 2;
        }
        const uint64_t bitis = zaman::ms() + KARSI_FIN_BEKLE_MS;
        while (c->durum == Durum::FinGitti && c->snd_una == c->snd_nxt && zaman::ms() < bitis) zaman::bekle_ms(1);
        if (c->durum != Durum::Bitti && c->durum != Durum::Koptu) rst_gonder(*c);
    }
    cpu::KesmesizBolge bolge;
    c->durum = Durum::Bos;
}
void birak(int t)
{
    Baglanti* c = tanitici(t);
    if (!c) return;
    cpu::KesmesizBolge bolge;
    if (c->durum != Durum::Bitti && c->durum != Durum::Reddedildi && c->durum != Durum::Koptu) rst_gonder(*c);
    c->durum = Durum::Bos;
}

Sonuc dinle(uint16_t port, int& d)
{
    if (!port) return Sonuc::Kapali;
    cpu::KesmesizBolge bolge;
    int bos = -1;
    for (int i = 0; i < DINLEYICI_AZAMI; i++) {
        if (dinleyiciler[i].dolu && dinleyiciler[i].port == port) return Sonuc::Dolu;
        if (!dinleyiciler[i].dolu && bos < 0) bos = i;
    }
    if (bos < 0) return Sonuc::Dolu;
    dinleyiciler[bos] = {true, port};
    d = bos;
    return Sonuc::Tamam;
}
Sonuc kabul(int d, int& t, uint32_t zaman_asimi_ms, Uc* uc)
{
    if (d < 0 || d >= DINLEYICI_AZAMI) return Sonuc::Kapali;
    const uint64_t bitis = zaman::ms() + zaman_asimi_ms;
    for (;;) {
        {
            cpu::KesmesizBolge bolge;
            if (!dinleyiciler[d].dolu) return Sonuc::Kapali;
            const uint64_t simdi = zaman::ms();
            for (auto& c : baglantilar) {
                if (c.durum == Durum::Bos || c.dinleyici != d) continue;
                if (c.durum == Durum::Kurulu || c.durum == Durum::KarsiKapatti) {
                    c.dinleyici = -1;
                    t = static_cast<int>(&c - baglantilar);
                    if (uc) *uc = {c.uzak_ip, c.uzak_port};
                    return Sonuc::Tamam;
                }
                if (c.durum != Durum::SynAlindi) {
                    c.durum = Durum::Bos;
                    continue;
                }
                if (simdi - c.syn_ms < SYN_RTO_MS << (c.deneme - 1)) continue;
                if (c.deneme >= SYN_DENEME) {
                    c.durum = Durum::Bos;
                    continue;
                }
                c.deneme++;
                c.syn_ms = simdi;
                synack_gonder(c);
            }
        }
        if (zaman::ms() >= bitis) return Sonuc::ZamanAsimi;
        zaman::bekle_ms(1);
    }
}
void dinlemeyi_kapat(int d)
{
    if (d < 0 || d >= DINLEYICI_AZAMI) return;
    cpu::KesmesizBolge bolge;
    dinleyiciler[d].dolu = false;
    for (auto& c : baglantilar) {
        if (c.durum == Durum::Bos || c.dinleyici != d) continue;
        if (c.durum != Durum::Koptu) rst_gonder(c);
        c.durum = Durum::Bos;
    }
}
Sonuc tara(uint32_t hedef, uint16_t bas, uint16_t son, TaramaBildirimi bildirim, void* baglam, TaramaOzeti& ozet, const volatile bool* iptal)
{
    ozet = {0, 0, 0};
    if (!ag::hazir()) return Sonuc::AgYok;
    if (!ag::adres_coz(hedef)) return Sonuc::AdresYok;
    {
        cpu::KesmesizBolge bolge;
        if (tarama_acik) return Sonuc::Dolu;
        tarama_hedefi = hedef;
        tarama_acik = true;
    }
    uint32_t sonraki = bas, etkin = 0;
    bool kesildi = false;
    while (sonraki <= son || etkin) {
        if (iptal && *iptal) {
            kesildi = true;
            break;
        }
        const uint64_t simdi = zaman::ms();
        for (auto& y : yoklamalar) {
            if (!y.dolu) {
                if (sonraki > son) continue;
                cpu::KesmesizBolge bolge;
                y.port = static_cast<uint16_t>(sonraki++);
                y.kaynak = kaynak_port_al();
                y.isn = isn_uret();
                y.son_ms = simdi;
                y.deneme = 1;
                y.bitti = false;
                y.dolu = true;
                etkin++;
                kesim_gonder(hedef, y.kaynak, y.port, y.isn, 0, F_SYN, ALIM_BOY, nullptr, 0);
                continue;
            }
            if (!y.bitti && simdi - y.son_ms >= SYN_RTO_MS) {
                cpu::KesmesizBolge bolge;
                if (y.bitti) continue;
                if (y.deneme == SYN_DENEME) {
                    y.sonuc = PortDurumu::Suzgecli;
                    y.bitti = true;
                } else {
                    y.deneme++;
                    y.son_ms = simdi;
                    kesim_gonder(hedef, y.kaynak, y.port, y.isn, 0, F_SYN, ALIM_BOY, nullptr, 0);
                }
            }
            if (y.bitti) {
                const PortDurumu d = y.sonuc;
                const uint16_t port = y.port;
                y.dolu = false;
                etkin--;
                if (d == PortDurumu::Acik) ozet.acik++;
                else if (d == PortDurumu::Kapali) ozet.kapali++;
                else ozet.suzgecli++;
                if (bildirim) bildirim(baglam, port, d);
            }
        }
        zaman::bekle_ms(2);
    }
    cpu::KesmesizBolge bolge;
    for (auto& y : yoklamalar) y.dolu = false;
    tarama_acik = false;
    return kesildi ? Sonuc::Iptal : Sonuc::Tamam;
}
void al(uint32_t kaynak, const uint8_t* s, uint32_t n)
{
    if (n < BASLIK) return;
    const uint32_t baslik = (s[12] >> 4) * 4u;
    if (baslik < BASLIK || baslik > n) return;
    if (kaynak == ag::bizim_ip()) return;
    if (ag::saglama_sozde(kaynak, ag::bizim_ip(), PROTO_TCP, s, n)) return;
    const Kesim g{al16(s), al16(s + 2), al32(s + 4), al32(s + 8), al16(s + 14), s[13], s, baslik, s + baslik, n - baslik};
    cpu::KesmesizBolge bolge;
    if (Baglanti* c = baglanti_bul(kaynak, g.kaynak_port, g.hedef_port)) {
        baglanti_al(*c, g);
        return;
    }
    if (yoklama_al(kaynak, g)) return;
    if (pasif_ac(kaynak, g)) return;
    if (g.bayrak & F_RST) return;
    if (g.bayrak & F_ACK) {
        kesim_gonder(kaynak, g.hedef_port, g.kaynak_port, g.ack, 0, F_RST, 0, nullptr, 0);
    } else {
        const uint32_t tutar = g.veri_boy + (g.bayrak & F_SYN ? 1 : 0) + (g.bayrak & F_FIN ? 1 : 0);
        kesim_gonder(kaynak, g.hedef_port, g.kaynak_port, 0, g.seq + tutar, F_RST | F_ACK, 0, nullptr, 0);
    }
}

namespace {

constexpr uint32_t T_IP = ag::ip_adresi(10, 0, 2, 77);
constexpr uint32_t T_ISN = 1000;
uint8_t yakalanan[BASLIK + 4 + MSS];
uint32_t yakalanan_boy = 0;
bool yakala(uint32_t, uint8_t, const void* p, uint32_t n)
{
    const auto* k = static_cast<const uint8_t*>(p);
    for (uint32_t i = 0; i < n; i++) yakalanan[i] = k[i];
    yakalanan_boy = n;
    return true;
}

uint8_t t_kesim[BASLIK + MSS + 64];
uint32_t kesim_kur(uint16_t kaynak, uint16_t hedef, uint32_t seq, uint32_t ack, uint8_t bayrak, const char* veri = nullptr, uint32_t n = 0, uint32_t pencere = 4096)
{
    uint8_t* s = t_kesim;
    koy16(s, kaynak);
    koy16(s + 2, hedef);
    koy32(s + 4, seq);
    koy32(s + 8, ack);
    s[12] = BASLIK / 4 << 4;
    s[13] = bayrak;
    koy16(s + 14, pencere);
    koy16(s + 16, 0);
    koy16(s + 18, 0);
    for (uint32_t i = 0; i < n; i++) s[BASLIK + i] = veri ? static_cast<uint8_t>(veri[i]) : static_cast<uint8_t>(i);
    koy16(s + 16, ag::saglama_sozde(T_IP, ag::bizim_ip(), PROTO_TCP, s, BASLIK + n));
    return BASLIK + n;
}
void sina(bool kosul, const char* neden)
{
    if (!kosul) cokme::panik(neden);
}
void ver(uint32_t n)
{
    yakalanan_boy = 0;
    al(T_IP, t_kesim, n);
}
uint8_t y_bayrak() { return yakalanan[13]; }
uint32_t y_seq() { return al32(yakalanan + 4); }
uint32_t y_ack() { return al32(yakalanan + 8); }
bool oku_esit(Baglanti& c, const char* beklenen, uint32_t n)
{
    uint8_t b[32];
    if (oku_hemen(c, b, sizeof b) != static_cast<int32_t>(n)) return false;
    for (uint32_t i = 0; i < n; i++)
        if (b[i] != static_cast<uint8_t>(beklenen[i])) return false;
    return true;
}

}

void oz_sinama()
{
    gonderici = yakala;
    uint32_t durum = 0;
    {
        uint8_t h[28] = {};
        h[20] = 1; h[21] = 2; h[22] = 4; h[23] = 0x02; h[24] = 0x18;
        sina(mss_oku(h, 28) == 536, "tcp: MSS okunamadi");
        h[23] = 0xFF; h[24] = 0xFF;
        sina(mss_oku(h, 28) == MSS, "tcp: buyuk MSS kisilmadi");
        sina(mss_oku(h, 22) == MSS_VARSAYILAN, "tcp: kesik secenek okundu");
        h[20] = 3; h[21] = 0;
        sina(mss_oku(h, 28) == MSS_VARSAYILAN, "tcp: sifir boylu secenek takildi");
        h[20] = 3; h[21] = 200;
        sina(mss_oku(h, 28) == MSS_VARSAYILAN, "tcp: tasan secenek okundu");
        durum++;
    }
    yakalanan_boy = 0;
    Baglanti* cp = baslat(T_IP, 80);
    sina(cp && yakalanan_boy == BASLIK + 4 && y_bayrak() == F_SYN && yakalanan[20] == 2 && al16(yakalanan + 22) == MSS, "tcp: SYN yanlis");
    sina(!ag::saglama_sozde(ag::bizim_ip(), T_IP, PROTO_TCP, yakalanan, yakalanan_boy), "tcp: SYN saglamasi yanlis");
    Baglanti& c = *cp;
    const uint16_t yerel = c.yerel_port;
    const uint32_t isn = y_seq();
    durum++;
    ver(kesim_kur(80, yerel, T_ISN, isn + 5, F_SYN | F_ACK));
    sina(c.durum == Durum::SynGitti && !yakalanan_boy, "tcp: yanlis onayli SYN-ACK kabul edildi");
    ver(kesim_kur(80, yerel, T_ISN, isn + 5, F_RST | F_ACK));
    sina(c.durum == Durum::SynGitti, "tcp: yanlis onayli RST kabul edildi");
    ver(kesim_kur(80, yerel, T_ISN, 0, F_RST));
    sina(c.durum == Durum::SynGitti, "tcp: onaysiz RST kabul edildi");
    durum++;
    ver(kesim_kur(80, yerel, T_ISN, isn + 1, F_SYN | F_ACK));
    sina(c.durum == Durum::Kurulu && y_bayrak() == F_ACK && y_ack() == T_ISN + 1 && y_seq() == isn + 1, "tcp: el sikisma bitmedi");
    durum++;
    uint32_t sira = T_ISN + 1;
    const uint32_t onay = isn + 1;
    ver(kesim_kur(80, yerel, sira, onay, F_ACK | F_PSH, "abc", 3));
    sina(yakalanan_boy == BASLIK && y_ack() == sira + 3, "tcp: veri onaylanmadi");
    sina(oku_esit(c, "abc", 3), "tcp: veri okunmadi");
    sira += 3;
    durum++;
    uint32_t n = kesim_kur(80, yerel, sira, onay, F_ACK, "xx", 2);
    t_kesim[16] ^= 1;
    ver(n);
    sina(!yakalanan_boy && !c.alim_dolu, "tcp: bozuk saglama kabul edildi");
    n = kesim_kur(80, yerel, sira, onay, F_ACK, "xx", 2);
    t_kesim[12] = 0x40;
    ver(n);
    sina(!yakalanan_boy && !c.alim_dolu, "tcp: kisa baslik kabul edildi");
    n = kesim_kur(80, yerel, sira, onay, F_ACK);
    t_kesim[12] = 0xF0;
    ver(n);
    sina(!yakalanan_boy, "tcp: tasan baslik kabul edildi");
    ver(10);
    sina(!yakalanan_boy, "tcp: kesik kesim kabul edildi");
    durum++;
    ver(kesim_kur(80, yerel, sira + 100, onay, F_ACK, "zz", 2));
    sina(yakalanan_boy == BASLIK && y_ack() == sira && !c.alim_dolu, "tcp: ileriden gelen kabul edildi");
    durum++;
    ver(kesim_kur(80, yerel, sira - 3, onay, F_ACK, "abc", 3));
    sina(y_ack() == sira && !c.alim_dolu, "tcp: tekrar veri alindi");
    ver(kesim_kur(80, yerel, sira - 1, onay, F_ACK, "cde", 3));
    sina(y_ack() == sira + 2 && oku_esit(c, "de", 2), "tcp: ortusen veri yanlis");
    sira += 2;
    durum++;
    ver(kesim_kur(80, yerel, sira + 1, onay, F_RST));
    sina(c.durum == Durum::Kurulu, "tcp: sirasi yanlis RST kabul edildi");
    durum++;
    c.snd_nxt = onay + 10;
    ver(kesim_kur(80, yerel, sira, onay + 11, F_ACK));
    sina(c.snd_una == onay && yakalanan_boy, "tcp: gelecegin onayi kabul edildi");
    ver(kesim_kur(80, yerel, sira, onay + 4, F_ACK, nullptr, 0, 777));
    sina(c.snd_una == onay + 4 && c.snd_wnd == 777 && !yakalanan_boy, "tcp: kismi onay ilerlemedi");
    ver(kesim_kur(80, yerel, sira, onay + 2, F_ACK));
    sina(c.snd_una == onay + 4, "tcp: onay geri gitti");
    ver(kesim_kur(80, yerel, sira, onay + 10, F_ACK));
    durum++;
    const uint32_t yeni_onay = onay + 10;
    for (uint32_t i = 0; i < 3; i++) {
        ver(kesim_kur(80, yerel, sira, yeni_onay, F_ACK, nullptr, MSS));
        const uint32_t beklenen = en_az(MSS, ALIM_BOY - i * MSS);
        sina(y_ack() == sira + beklenen, "tcp: tampon tasmasi");
        sira += beklenen;
    }
    ver(kesim_kur(80, yerel, sira, yeni_onay, F_ACK | F_FIN, "x", 1));
    sina(y_ack() == sira && c.alim_dolu == ALIM_BOY && !c.karsi_fin, "tcp: dolu tamponda FIN islendi");
    sina(!al16(yakalanan + 14), "tcp: dolu tamponda pencere sifir degil");
    uint8_t bosalt[ALIM_BOY];
    sina(oku_hemen(c, bosalt, sizeof bosalt) == static_cast<int32_t>(ALIM_BOY), "tcp: tampon bosalmadi");
    for (uint32_t i = 0; i < ALIM_BOY; i++) sina(bosalt[i] == static_cast<uint8_t>(i % MSS), "tcp: halka bozuldu");
    durum++;
    ver(kesim_kur(80, yerel, sira, yeni_onay, F_ACK | F_FIN, "son", 3));
    sina(c.durum == Durum::KarsiKapatti && c.karsi_fin && y_ack() == sira + 4, "tcp: FIN islenmedi");
    sina(oku_esit(c, "son", 3), "tcp: FIN verisi okunmadi");
    durum++;
    ver(kesim_kur(80, yerel, sira + 4, yeni_onay, F_RST));
    sina(c.durum == Durum::Koptu, "tcp: gecerli RST islenmedi");
    c.durum = Durum::Bos;
    durum++;
    ver(kesim_kur(80, 1234, 500, 0, F_SYN));
    sina(y_bayrak() == (F_RST | F_ACK) && y_ack() == 501, "tcp: kapali porta SYN cevabi yanlis");
    ver(kesim_kur(80, 1234, 500, 900, F_ACK));
    sina(y_bayrak() == F_RST && y_seq() == 900, "tcp: kapali porta ACK cevabi yanlis");
    ver(kesim_kur(80, 1234, 500, 0, F_RST));
    sina(!yakalanan_boy, "tcp: RST'ye cevap verildi");
    yakalanan_boy = 0;
    al(ag::bizim_ip(), t_kesim, kesim_kur(80, 1234, 500, 0, F_SYN));
    sina(!yakalanan_boy, "tcp: kendi adresimizden gelen islendi");
    durum++;
    tarama_hedefi = T_IP;
    tarama_acik = true;
    Yoklama& y = yoklamalar[0];
    y = {};
    y.dolu = true;
    y.port = 443;
    y.kaynak = 50000;
    y.isn = 77;
    ver(kesim_kur(443, 50000, 300, 99, F_SYN | F_ACK));
    sina(!y.bitti && !yakalanan_boy, "tcp: yanlis onayli yoklama cevabi islendi");
    ver(kesim_kur(443, 50000, 300, 78, F_SYN | F_ACK));
    sina(y.bitti && y.sonuc == PortDurumu::Acik && y_bayrak() == F_RST && y_seq() == 78, "tcp: acik port yanlis");
    y.bitti = false;
    ver(kesim_kur(443, 50000, 0, 78, F_RST | F_ACK));
    sina(y.bitti && y.sonuc == PortDurumu::Kapali && !yakalanan_boy, "tcp: kapali port yanlis");
    y = {};
    tarama_acik = false;
    durum++;
    int d = -1, d2 = -1, t = -1;
    sina(dinle(0, d) == Sonuc::Kapali, "tcp: sifir port dinlendi");
    sina(dinle(8080, d) == Sonuc::Tamam && dinle(8080, d2) == Sonuc::Dolu, "tcp: ayni port iki kez dinlendi");
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi, "tcp: bos dinleyici baglanti verdi");
    sina(kabul(-1, t, 0) == Sonuc::Kapali && kabul(DINLEYICI_AZAMI, t, 0) == Sonuc::Kapali && kabul(d + 1, t, 0) == Sonuc::Kapali, "tcp: gecersiz dinleyici kabul etti");
    Baglanti* gp = baslat(T_IP, 81);
    sina(gp && gp->dinleyici == -1, "tcp: giden baglanti dinleyiciye bagli");
    ver(kesim_kur(81, gp->yerel_port, T_ISN, gp->snd_nxt, F_SYN | F_ACK));
    sina(gp->durum == Durum::Kurulu && kabul(d, t, 0) == Sonuc::ZamanAsimi, "tcp: giden baglanti dinleyiciye verildi");
    gp->durum = Durum::Bos;
    durum++;
    ver(kesim_kur(5000, 8080, 700, 0, F_SYN));
    sina(yakalanan_boy == BASLIK + 4 && y_bayrak() == (F_SYN | F_ACK) && y_ack() == 701 && yakalanan[20] == 2 && al16(yakalanan + 22) == MSS, "tcp: SYN-ACK yanlis");
    sina(!ag::saglama_sozde(ag::bizim_ip(), T_IP, PROTO_TCP, yakalanan, yakalanan_boy), "tcp: SYN-ACK saglamasi yanlis");
    const uint32_t sisn = y_seq();
    Baglanti* sp = baglanti_bul(T_IP, 5000, 8080);
    sina(sp && sp->durum == Durum::SynAlindi && sp->dinleyici == d, "tcp: yarim baglanti kurulmadi");
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi, "tcp: yarim baglanti verildi");
    ver(kesim_kur(5000, 8080, 700, 0, F_SYN));
    sina(y_bayrak() == (F_SYN | F_ACK) && y_seq() == sisn && y_ack() == 701, "tcp: tekrar SYN'e SYN-ACK yinelenmedi");
    ver(kesim_kur(5000, 8080, 650, 0, F_SYN));
    sina(!yakalanan_boy && sp->durum == Durum::SynAlindi, "tcp: baska sirali SYN islendi");
    ver(kesim_kur(5000, 8080, 701, sisn + 9, F_ACK));
    sina(y_bayrak() == F_RST && y_seq() == sisn + 9 && sp->durum == Durum::SynAlindi, "tcp: yanlis onay kabul edildi");
    ver(kesim_kur(5000, 8080, 702, 0, F_RST));
    sina(sp->durum == Durum::SynAlindi, "tcp: sirasi yanlis RST yarim baglantiyi kapatti");
    ver(kesim_kur(5000, 8080, 701, sisn + 1, F_PSH, "x", 1));
    sina(!yakalanan_boy && sp->durum == Durum::SynAlindi, "tcp: onaysiz kesim baglanti kurdu");
    ver(kesim_kur(5000, 8080, 701, sisn + 1, F_ACK | F_PSH, "hi", 2));
    sina(sp->durum == Durum::Kurulu && y_ack() == 703 && sp->alim_dolu == 2, "tcp: ucuncu adim islenmedi");
    Uc uc{};
    sina(kabul(d, t, 0, &uc) == Sonuc::Tamam && &baglantilar[t] == sp && sp->dinleyici == -1 && uc.ip == T_IP && uc.port == 5000, "tcp: kurulan baglanti verilmedi");
    sina(oku_esit(*sp, "hi", 2), "tcp: ilk veri okunmadi");
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi, "tcp: baglanti iki kez verildi");
    sp->durum = Durum::Bos;
    durum++;
    sina(dinle(8081, d2) == Sonuc::Tamam, "tcp: ikinci dinleyici acilmadi");
    ver(kesim_kur(5001, 8081, 40, 0, F_SYN));
    Baglanti* ip2 = baglanti_bul(T_IP, 5001, 8081);
    sina(ip2 && ip2->dinleyici == d2, "tcp: ikinci dinleyiciye baglanti gelmedi");
    ver(kesim_kur(5001, 8081, 41, ip2->snd_nxt, F_ACK));
    sina(ip2->durum == Durum::Kurulu && kabul(d, t, 0) == Sonuc::ZamanAsimi, "tcp: baska dinleyicinin baglantisi verildi");
    dinlemeyi_kapat(d2);
    sina(ip2->durum == Durum::Bos && y_bayrak() == (F_RST | F_ACK), "tcp: kabul edilmemis baglanti kapanmadi");
    durum++;
    ver(kesim_kur(6001, 8080, 100, 0, F_SYN));
    ver(kesim_kur(6002, 8080, 200, 0, F_SYN));
    sina(baglanti_bul(T_IP, 6001, 8080) && baglanti_bul(T_IP, 6002, 8080), "tcp: birikim dolmadan SYN reddedildi");
    ver(kesim_kur(6003, 8080, 300, 0, F_SYN));
    sina(y_bayrak() == (F_SYN | F_ACK) && !baglanti_bul(T_IP, 6001, 8080) && baglanti_bul(T_IP, 6002, 8080) && baglanti_bul(T_IP, 6003, 8080), "tcp: en eski yarim baglanti atilmadi");
    Baglanti* b2 = baglanti_bul(T_IP, 6002, 8080);
    Baglanti* b3 = baglanti_bul(T_IP, 6003, 8080);
    ver(kesim_kur(6002, 8080, 201, b2->snd_nxt, F_ACK));
    ver(kesim_kur(6003, 8080, 301, b3->snd_nxt, F_ACK));
    sina(b2->durum == Durum::Kurulu && b3->durum == Durum::Kurulu, "tcp: birikimdeki el sikismalar bitmedi");
    ver(kesim_kur(6004, 8080, 400, 0, F_SYN));
    sina(!yakalanan_boy && !baglanti_bul(T_IP, 6004, 8080), "tcp: dolu birikime SYN alindi");
    ver(kesim_kur(6002, 8080, 201, 0, F_RST));
    sina(b2->durum == Durum::Koptu, "tcp: birikimde RST islenmedi");
    sina(kabul(d, t, 0) == Sonuc::Tamam && &baglantilar[t] == b3, "tcp: birikimdeki baglanti verilmedi");
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && b2->durum == Durum::Bos, "tcp: kopan birikim temizlenmedi");
    b3->durum = Durum::Bos;
    durum++;
    ver(kesim_kur(7001, 8080, 900, 0, F_SYN));
    Baglanti* yp = baglanti_bul(T_IP, 7001, 8080);
    const uint32_t yisn = y_seq();
    yakalanan_boy = 0;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && !yakalanan_boy, "tcp: SYN-ACK erken yinelendi");
    yp->syn_ms -= SYN_RTO_MS;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && y_bayrak() == (F_SYN | F_ACK) && y_seq() == yisn && yp->deneme == 2, "tcp: SYN-ACK yeniden gonderilmedi");
    yp->syn_ms -= SYN_RTO_MS;
    yakalanan_boy = 0;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && !yakalanan_boy && yp->deneme == 2, "tcp: SYN-ACK araligi ikiye katlanmadi");
    yp->syn_ms -= SYN_RTO_MS;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && yakalanan_boy && yp->deneme == 3, "tcp: ikinci SYN-ACK yinelemesi yok");
    yp->syn_ms -= 2 * SYN_RTO_MS;
    yakalanan_boy = 0;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && yp->durum == Durum::SynAlindi && !yakalanan_boy, "tcp: yarim baglanti erken atildi");
    yp->syn_ms -= 2 * SYN_RTO_MS;
    sina(kabul(d, t, 0) == Sonuc::ZamanAsimi && yp->durum == Durum::Bos && !yakalanan_boy, "tcp: suresi dolan yarim baglanti kaldi");
    durum++;
    ver(kesim_kur(7002, 8080, 50, 0, F_SYN | F_FIN));
    sina(y_bayrak() == (F_RST | F_ACK) && !baglanti_bul(T_IP, 7002, 8080), "tcp: SYN+FIN baglanti acti");
    ver(kesim_kur(7002, 8080, 50, 1234, F_ACK));
    sina(y_bayrak() == F_RST && y_seq() == 1234 && !baglanti_bul(T_IP, 7002, 8080), "tcp: dinleyiciye yalniz ACK baglanti acti");
    ver(kesim_kur(7003, 8080, 60, 0, F_SYN));
    Baglanti* kp = baglanti_bul(T_IP, 7003, 8080);
    yakalanan_boy = 0;
    dinlemeyi_kapat(d);
    sina(kp && kp->durum == Durum::Bos && (y_bayrak() & F_RST), "tcp: dinleyici kapaninca yarim baglanti kaldi");
    ver(kesim_kur(7004, 8080, 70, 0, F_SYN));
    sina(y_bayrak() == (F_RST | F_ACK) && kabul(d, t, 0) == Sonuc::Kapali, "tcp: kapali dinleyici baglanti aldi");
    int dd[DINLEYICI_AZAMI];
    for (int i = 0; i < DINLEYICI_AZAMI; i++) sina(dinle(static_cast<uint16_t>(9000 + i), dd[i]) == Sonuc::Tamam, "tcp: dinleyici acilmadi");
    sina(dinle(9100, d2) == Sonuc::Dolu, "tcp: dinleyici tablosu tasti");
    for (int i = 0; i < DINLEYICI_AZAMI; i++) dinlemeyi_kapat(dd[i]);
    durum++;
    gonderici = ag::ip_gonder;
    {
        uint32_t ayni_isn = 0, sirali_port = 0;
        for (int i = 0; i < 8; i++) {
            if (isn_uret() == isn_uret()) ayni_isn++;
            const uint16_t p = kaynak_port_al();
            if (kaynak_port_al() == p + 1) sirali_port++;
        }
        sina(ayni_isn < 8, "tcp: ilk sira sabit");
        sina(sirali_port < 8, "tcp: kaynak port tahmin edilebilir");
    }
    seri::yaz("tcp oz sinama: ");
    seri::yaz_sayi(durum);
    seri::yaz(" durum dogru (el sikisma, sira, RST, FIN, tampon, yoklama, dinleme, birikim).\n");
}

}
