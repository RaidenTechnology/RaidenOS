#include "kesme.hpp"
#include "cpu.hpp"
#include "gdt.hpp"
#include "../../cokme.hpp"
#include "../../surec/surec.hpp"

namespace kesme {

namespace {

struct [[gnu::packed]] Kapi {
    uint16_t ofs_dusuk;
    uint16_t secici;
    uint8_t  ist;           // alt 3 bit: IST indeksi
    uint8_t  tip;           // var | DPL | kapı tipi
    uint16_t ofs_orta;
    uint32_t ofs_yuksek;
    uint32_t _ayrilmis;
};
static_assert(sizeof(Kapi) == 16);

// 0x8E: var, DPL0, 64 bit kesme kapısı (girişte IF temizlenir, yani bir
// istisna işlenirken başka kesme araya giremez).
constexpr uint8_t KESME_KAPISI = 0x8E;
constexpr uint8_t CIFT_HATA = 8, NMI = 2, MAKINE_DENETIMI = 18;

// Bunlar yığına güvenemez. syscall girişinin ilk komutlarında rsp hâlâ sürecindir;
// IF kapalı olsa da NMI ve #MC gelebilir, ayrı yığın olmasa süreç belleğine itilirdi.
constexpr bool ayri_yigin_mi(int v) { return v == CIFT_HATA || v == NMI || v == MAKINE_DENETIMI; }

alignas(16) Kapi tablo[256];

void kapi_kur(uint8_t vektor, uint64_t giris, uint8_t ist)
{
    Kapi& k = tablo[vektor];
    k.ofs_dusuk = giris & 0xFFFF;
    k.secici = gdt::CEKIRDEK_KOD;
    k.ist = ist;
    k.tip = KESME_KAPISI;
    k.ofs_orta = (giris >> 16) & 0xFFFF;
    k.ofs_yuksek = static_cast<uint32_t>(giris >> 32);
    k._ayrilmis = 0;
}

Isleyici isleyiciler[256];

} // namespace

extern "C" const uint64_t kesme_girisleri[ISTISNA_SAYISI];
extern "C" char kesme_donanim_basi[];

void kur()
{
    for (int v = 0; v < ISTISNA_SAYISI; v++)
        kapi_kur(static_cast<uint8_t>(v), kesme_girisleri[v], ayri_yigin_mi(v) ? gdt::IST_CIFT_HATA : 0);
    for (int v = ISTISNA_SAYISI; v < 256; v++)
        kapi_kur(static_cast<uint8_t>(v), reinterpret_cast<uint64_t>(kesme_donanim_basi) + (v - ISTISNA_SAYISI) * 16, 0);

    const cpu::TabloIsaretcisi isaretci{sizeof(tablo) - 1, reinterpret_cast<uint64_t>(tablo)};
    cpu::idt_yukle(&isaretci);
}

void yukle()
{
    const cpu::TabloIsaretcisi isaretci{sizeof(tablo) - 1, reinterpret_cast<uint64_t>(tablo)};
    cpu::idt_yukle(&isaretci);
}

void isleyici_kaydet(uint8_t vektor, Isleyici isleyici)
{
    if (vektor < ISTISNA_SAYISI) cokme::panik("kesme: istisna vektorune isleyici kaydedilemez");
    if (isleyiciler[vektor] && isleyici) cokme::panik("kesme: vektorun zaten bir isleyicisi var");
    isleyiciler[vektor] = isleyici;
}

} // namespace kesme

// kesme.S buraya System V ile gelir.
extern "C" void kesme_isle(kesme::Cerceve* c)
{
    const bool halka3 = (c->cs & 3) == 3;
    if (c->vektor < kesme::ISTISNA_SAYISI) {
        // Süreç kendi hatasıyla ölür; donanım hataları sürecin suçu değildir.
        if (halka3 && !kesme::ayri_yigin_mi(static_cast<int>(c->vektor)))
            surec::istisna({c->vektor, c->hata_kodu, c->rip, c->rsp});
        cokme::istisna(*c);
    }
    if (kesme::Isleyici f = kesme::isleyiciler[c->vektor]) {
        f(*c);
        if (halka3) surec::donus_denetimi();
        return;
    }
    // Sahibi olmayan bir kesme: ya bir aygıtı yanlış yapılandırdık ya da
    // tabloda bir vektörü unuttuk. Sessizce yutmak ikisini de gizlerdi.
    cokme::istisna(*c);
}
