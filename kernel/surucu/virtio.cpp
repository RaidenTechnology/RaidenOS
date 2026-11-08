#include "virtio.hpp"
#include "../arch/x86_64/apic.hpp"

namespace virtio {

namespace {

// Yetenek türleri (§4.1.4) ve MSI-X (PCI).
constexpr uint8_t YETENEK_SATICI = 0x09, YETENEK_MSIX = 0x11;
constexpr uint8_t TUR_ORTAK = 1, TUR_BILDIRIM = 2, TUR_AYGIT = 4;

} // namespace

Yetenekler yetenekleri_oku(const pci::Aygit& a)
{
    Yetenekler y;
    for (uint8_t o = pci::yetenek_bul(a, YETENEK_SATICI); o; o = pci::yetenek_bul(a, YETENEK_SATICI, o)) {
        const uint8_t tur = pci::oku8(a, o + 3), bar = pci::oku8(a, o + 4);
        if (tur != TUR_ORTAK && tur != TUR_BILDIRIM && tur != TUR_AYGIT) continue;
        volatile uint8_t* taban = pci::bar_esle(a, bar);
        if (!taban) continue;
        volatile uint8_t* p = taban + pci::oku32(a, o + 8);
        if (tur == TUR_ORTAK) y.ortak = p;
        else if (tur == TUR_AYGIT) y.aygit = p;
        else {
            y.bildirim = p;
            y.carpan = pci::oku32(a, o + 16);
        }
    }
    return y;
}

bool msix_kur(const pci::Aygit& a, uint8_t vektor)
{
    const uint8_t o = pci::yetenek_bul(a, YETENEK_MSIX);
    if (!o) return false;
    const uint32_t tablo = pci::oku32(a, o + 4);
    volatile uint8_t* taban = pci::bar_esle(a, tablo & 7);
    if (!taban) return false;
    auto* g = reinterpret_cast<volatile uint32_t*>(taban + (tablo & ~7u));
    g[0] = 0xFEE00000u | apic::kimlik() << 12;
    g[1] = 0;
    g[2] = vektor;
    g[3] = 0;                                   // maskeli değil
    pci::yaz16(a, o + 2, pci::oku16(a, o + 2) | 1 << 15);
    return true;
}

bool ozellik_anlas(volatile uint8_t* ortak, uint64_t zorunlu, uint64_t istege_bagli, uint64_t& kabul)
{
    yaz<uint8_t>(ortak, DURUM, 0);
    while (oku<uint8_t>(ortak, DURUM)) {}
    yaz<uint8_t>(ortak, DURUM, D_TANIDI);
    yaz<uint8_t>(ortak, DURUM, D_TANIDI | D_SURUCU);

    yaz<uint32_t>(ortak, OZELLIK_SEC, 0);
    uint64_t sunulan = oku<uint32_t>(ortak, OZELLIK);
    yaz<uint32_t>(ortak, OZELLIK_SEC, 1);
    sunulan |= static_cast<uint64_t>(oku<uint32_t>(ortak, OZELLIK)) << 32;
    if ((sunulan & zorunlu) != zorunlu) return false;

    kabul = zorunlu | (sunulan & istege_bagli);
    yaz<uint32_t>(ortak, SURUCU_SEC, 0);
    yaz<uint32_t>(ortak, SURUCU, static_cast<uint32_t>(kabul));
    yaz<uint32_t>(ortak, SURUCU_SEC, 1);
    yaz<uint32_t>(ortak, SURUCU, static_cast<uint32_t>(kabul >> 32));
    yaz<uint8_t>(ortak, DURUM, D_TANIDI | D_SURUCU | D_OZELLIK_TAMAM);
    return oku<uint8_t>(ortak, DURUM) & D_OZELLIK_TAMAM;
}

} // namespace virtio
