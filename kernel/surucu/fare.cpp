#include "fare.hpp"
#include "i8042.hpp"
#include "seri.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/io.hpp"
#include "../arch/x86_64/ioapic.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../cokme.hpp"
#include "../kripto/rastgele.hpp"
#include "../zaman.hpp"

namespace fare {

namespace {

using namespace i8042;
constexpr uint8_t IRQ = 12;
constexpr uint8_t ACK = 0xFA;
constexpr uint8_t BAYT_HIZA = 1 << 3;
constexpr uint8_t BAYT_X_ISARET = 1 << 4;
constexpr uint8_t BAYT_Y_ISARET = 1 << 5;
constexpr uint8_t BAYT_X_TASMA = 1 << 6;
constexpr uint8_t BAYT_Y_TASMA = 1 << 7;
constexpr uint32_t HALKA = 64;
constexpr uint64_t ARA_MS = 50;
struct Cozucu {
    uint8_t paket_boy = 3;
    uint8_t kac = 0;
    uint8_t b[4] = {};
    uint64_t son_ms = 0;
};
Cozucu cozucu;
Olay halka[HALKA];
volatile uint32_t bas = 0, son = 0;
volatile uint64_t kayip_sayisi = 0;
int32_t birikim_x = 0, birikim_y = 0, birikim_z = 0;
uint8_t dugme_durumu = 0, dugme_basilan = 0;
bool kurulu = false;
bool bayt_isle(Cozucu& c, uint8_t bayt, uint64_t simdi, Olay& o)
{
    if (c.kac && simdi - c.son_ms > ARA_MS) c.kac = 0;
    c.son_ms = simdi;
    if (!c.kac && !(bayt & BAYT_HIZA)) return false;
    c.b[c.kac++] = bayt;
    if (c.kac < c.paket_boy) return false;
    c.kac = 0;
    const uint8_t b0 = c.b[0];
    if (b0 & (BAYT_X_TASMA | BAYT_Y_TASMA)) return false;
    const int dx = c.b[1] - ((b0 & BAYT_X_ISARET) ? 256 : 0);
    const int dy = c.b[2] - ((b0 & BAYT_Y_ISARET) ? 256 : 0);
    o.dx = static_cast<int16_t>(dx);
    o.dy = static_cast<int16_t>(-dy);
    o.tekerlek = c.paket_boy == 4 ? static_cast<int8_t>(c.b[3]) : static_cast<int8_t>(0);
    o.dugmeler = static_cast<uint8_t>(b0 & (SOL | SAG | ORTA));
    return true;
}
void halkaya_koy(const Olay& o)
{
    const uint32_t s = son;
    if ((s + 1) % HALKA == bas) {
        kayip_sayisi = kayip_sayisi + 1;
        return;
    }
    halka[s] = o;
    son = (s + 1) % HALKA;
}
void dugme_isle(uint8_t yeni)
{
    const uint8_t eski = __atomic_exchange_n(&dugme_durumu, yeni, __ATOMIC_RELAXED);
    __atomic_fetch_or(&dugme_basilan, static_cast<uint8_t>(yeni & ~eski), __ATOMIC_RELAXED);
}
void isleyici(kesme::Cerceve&)
{
    rastgele::olay(cpu::tsc());
    const uint8_t d = io::inb(DURUM);
    if ((d & CIKIS_DOLU) && (d & IKINCI_PORT)) {
        const uint8_t b = io::inb(VERI);
        Olay o;
        if (bayt_isle(cozucu, b, zaman::ms(), o)) {
            halkaya_koy(o);
            __atomic_fetch_add(&birikim_x, o.dx, __ATOMIC_RELAXED);
            __atomic_fetch_add(&birikim_y, o.dy, __ATOMIC_RELAXED);
            __atomic_fetch_add(&birikim_z, o.tekerlek, __ATOMIC_RELAXED);
            dugme_isle(o.dugmeler);
        }
    }
    apic::eoi();
}
bool yanit_oku(uint8_t& b, uint64_t sure_ms = ZAMAN_ASIMI_MS)
{
    const uint64_t bitis = zaman::ms() + sure_ms;
    while (zaman::ms() <= bitis) {
        const uint8_t d = io::inb(DURUM);
        if (!(d & CIKIS_DOLU)) continue;
        const uint8_t v = io::inb(VERI);
        if (d & IKINCI_PORT) {
            b = v;
            return true;
        }
    }
    return false;
}
bool gonder(uint8_t b)
{
    uint8_t y;
    return komut(0xD4) && veri_yaz(b) && yanit_oku(y) && y == ACK;
}
bool ornekleme(uint8_t hiz) { return gonder(0xF3) && gonder(hiz); }
bool tekerlegi_ac()
{
    uint8_t kimlik;
    if (!ornekleme(200) || !ornekleme(100) || !ornekleme(80) || !gonder(0xF2) || !yanit_oku(kimlik)) return false;
    return kimlik == 3;
}
bool yok(const char* neden)
{
    (void)komut(0xA7);
    seri::yaz("Fare      : yok (");
    seri::yaz(neden);
    seri::yaz(")\n");
    return false;
}

}

bool kur()
{
    cpu::KesmesizBolge bolge;
    uint8_t yap, b;
    if (!komut(0xA8) || !komut(0x20) || !veri_oku(yap)) return yok("8042 komut almiyor");
    if (!komut(0xA9) || !veri_oku(b) || b != 0x00) return yok("2. port sinamasi gecmedi");
    if (!komut(0xA8)) return yok("2. port acilamadi");
    uint8_t ack, bat, kimlik;
    if (!komut(0xD4) || !veri_yaz(0xFF)) return yok("sifirlama gonderilemedi");
    if (!yanit_oku(ack, SIFIRLAMA_MS) || !yanit_oku(bat, SIFIRLAMA_MS) || !yanit_oku(kimlik, SIFIRLAMA_MS) || ack != ACK || bat != 0xAA)
        return yok("sifirlamaya FA AA ile cevap vermedi");
    if (!gonder(0xF6)) return yok("varsayilanlar yuklenemedi");
    const bool tekerlek = tekerlegi_ac();
    cozucu = Cozucu{};
    cozucu.paket_boy = tekerlek ? 4 : 3;
    if (!gonder(0xF4)) return yok("veri akisi acilamadi");
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + IRQ, isleyici);
    ioapic::isa_ac(IRQ);
    if (!yapilandirma_yaz(static_cast<uint8_t>((yap | YAP_IRQ12) & ~YAP_PORT2_KAPALI))) return yok("IRQ12 acilamadi");
    kurulu = true;
    seri::yaz("Fare      : PS/2, ");
    seri::yaz(tekerlek ? "tekerlekli" : "tekerleksiz");
    seri::yaz("; IRQ12 -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_ISA_TABANI + IRQ);
    seri::yaz("\n");
    return true;
}
bool oku(Olay& o)
{
    cpu::KesmesizBolge bolge;
    if (bas == son) return false;
    o = halka[bas];
    bas = (bas + 1) % HALKA;
    return true;
}
uint64_t kayip() { return kayip_sayisi; }
bool var() { return kurulu; }
void birikim(int32_t& dx, int32_t& dy)
{
    dx = __atomic_exchange_n(&birikim_x, 0, __ATOMIC_RELAXED);
    dy = __atomic_exchange_n(&birikim_y, 0, __ATOMIC_RELAXED);
}
int32_t tekerlek()
{
    return __atomic_exchange_n(&birikim_z, 0, __ATOMIC_RELAXED);
}
uint8_t dugmeler(uint8_t& basilan)
{
    basilan = __atomic_exchange_n(&dugme_basilan, 0, __ATOMIC_RELAXED);
    return __atomic_load_n(&dugme_durumu, __ATOMIC_RELAXED);
}
void durum_yaz()
{
    if (!kurulu) {
        seri::yaz("fare: yok\n");
        return;
    }
    int64_t dx = 0, dy = 0, tekerlek = 0;
    uint64_t adet = 0;
    uint8_t dugmeler = 0;
    Olay o;
    while (oku(o)) {
        adet++;
        dx += o.dx;
        dy += o.dy;
        tekerlek += o.tekerlek;
        dugmeler |= o.dugmeler;
    }
    const auto isaretli = [](int64_t v) {
        if (v < 0) seri::yaz("-");
        seri::yaz_sayi(static_cast<uint64_t>(v < 0 ? -v : v));
    };
    seri::yaz("fare: ");
    seri::yaz_sayi(adet);
    seri::yaz(" olay, dx ");
    isaretli(dx);
    seri::yaz(", dy ");
    isaretli(dy);
    seri::yaz(", tekerlek ");
    isaretli(tekerlek);
    seri::yaz(", dugmeler ");
    seri::yaz_sayi(dugmeler);
    seri::yaz(", kayip ");
    seri::yaz_sayi(kayip_sayisi);
    seri::yaz("\n");
}
void oz_sinama()
{
    struct Ornek {
        const char* ad;
        uint8_t boy;
        uint8_t baytlar[9];
        uint8_t adet;
        bool olay_var;
        int16_t dx, dy;
        int8_t tekerlek;
        uint8_t dugmeler;
    };
    const Ornek ornekler[] = {
        {"artilar", 3, {0x08, 5, 7}, 3, true, 5, -7, 0, 0},
        {"eksi x", 3, {0x18, 0xFB, 0}, 3, true, -5, 0, 0, 0},
        {"eksi y", 3, {0x28, 0, 0xF9}, 3, true, 0, 7, 0, 0},
        {"en eksi", 3, {0x38, 0, 0}, 3, true, -256, 256, 0, 0},
        {"sol", 3, {0x09, 0, 0}, 3, true, 0, 0, 0, SOL},
        {"sag orta", 3, {0x0E, 0, 0}, 3, true, 0, 0, 0, SAG | ORTA},
        {"x tasti", 3, {0x48, 9, 9}, 3, false, 0, 0, 0, 0},
        {"y tasti", 3, {0x88, 9, 9}, 3, false, 0, 0, 0, 0},
        {"hizasiz bayt atlanir", 3, {0x00, 0x08, 1, 2}, 4, true, 1, -2, 0, 0},
        {"tekerlek asagi", 4, {0x08, 0, 0, 0x01}, 4, true, 0, 0, 1, 0},
        {"tekerlek yukari", 4, {0x08, 0, 0, 0xFF}, 4, true, 0, 0, -1, 0},
    };
    uint32_t iyi = 0;
    for (const Ornek& s : ornekler) {
        Cozucu c;
        c.paket_boy = s.boy;
        Olay o{};
        bool var = false;
        for (uint8_t i = 0; i < s.adet; i++)
            if (bayt_isle(c, s.baytlar[i], 1000, o)) var = true;
        const bool dogru = var == s.olay_var && (!var || (o.dx == s.dx && o.dy == s.dy && o.tekerlek == s.tekerlek && o.dugmeler == s.dugmeler)) && c.kac == 0;
        if (!dogru) {
            seri::yaz("fare oz sinama: ");
            seri::yaz(s.ad);
            seri::yaz("\n");
            cokme::panik("fare oz sinama: paket yanlis cozuldu");
        }
        iyi++;
    }
    Cozucu c;
    Olay o{};
    if (bayt_isle(c, 0x08, 1000, o) || bayt_isle(c, 1, 1000 + ARA_MS, o) || !c.kac) cokme::panik("fare oz sinama: sinirdaki ara paketi bozdu");
    if (bayt_isle(c, 0x08, 1001 + 2 * ARA_MS, o) || c.kac != 1) cokme::panik("fare oz sinama: yarim paket zamanasiminda atilmadi");
    uint8_t basilan;
    dugme_isle(SOL);
    if (dugmeler(basilan) != SOL || basilan != SOL || dugmeler(basilan) != SOL || basilan) cokme::panik("fare oz sinama: basma kenari bir kez bildirilmedi");
    dugme_isle(SOL | SAG);
    if (dugmeler(basilan) != (SOL | SAG) || basilan != SAG) cokme::panik("fare oz sinama: ikinci dugmenin basma kenari yanlis");
    dugme_isle(0);
    dugme_isle(SOL);
    dugme_isle(0);
    if (dugmeler(basilan) != 0 || basilan != SOL || dugmeler(basilan) != 0 || basilan) cokme::panik("fare oz sinama: iki okuma arasindaki tiklama kayboldu");
    seri::yaz("fare oz sinama: ");
    seri::yaz_sayi(iyi);
    seri::yaz(" paket dogru cozuldu (isaret, tasma, hiza, tekerlek, zaman asimi).\n");
}

}
