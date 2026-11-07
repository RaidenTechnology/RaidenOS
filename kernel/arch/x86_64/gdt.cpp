#include "gdt.hpp"
#include "cpu.hpp"
#include "yerel.hpp"

namespace gdt {

namespace {

// Erişim baytı ve bayraklar, Intel SDM Cilt 3, 3.4.5:
//   9A = var, DPL0, kod, oku/çalıştır     F A = aynısı DPL3
//   92 = var, DPL0, veri, oku/yaz         F 2 = aynısı DPL3
//   A (bayrak) = 4 KiB ayrıntı + L (64 bit kod)   C = 4 KiB + 32 bit (veri için önemsiz)
constexpr uint64_t BOS             = 0;
constexpr uint64_t KOD_HALKA0      = 0x00AF9A000000FFFF;
constexpr uint64_t VERI_HALKA0     = 0x00CF92000000FFFF;
constexpr uint64_t VERI_HALKA3     = 0x00CFF2000000FFFF;
constexpr uint64_t KOD_HALKA3      = 0x00AFFA000000FFFF;

} // namespace

void kur()
{
    yerel::Veri& v = yerel::bu();
    uint64_t* tablo = v.gdt;
    tablo[0] = BOS;
    tablo[1] = KOD_HALKA0;
    tablo[2] = VERI_HALKA0;
    tablo[3] = VERI_HALKA3;
    tablo[4] = KOD_HALKA3;

    v.tss.iopb = sizeof(yerel::Tss);
    v.tss.ist[IST_CIFT_HATA - 1] = reinterpret_cast<uint64_t>(v.cift_hata_yigini + sizeof(v.cift_hata_yigini));

    // TSS tanımlayıcısı 64 bit modda iki girdi kaplar: taban 64 bit.
    const uint64_t taban = reinterpret_cast<uint64_t>(&v.tss);
    const uint64_t sinir = sizeof(yerel::Tss) - 1;
    tablo[5] = (sinir & 0xFFFF)
             | ((taban & 0xFFFFFF) << 16)
             | (0x89ULL << 40)                  // var, DPL0, tip 9 = boşta 64 bit TSS
             | (((sinir >> 16) & 0xF) << 48)
             | (((taban >> 24) & 0xFF) << 56);
    tablo[6] = taban >> 32;

    // gdt_yukle segmentleri yeniler; gs seçicisini yüklemek GS_BASE'i sıfırlar
    // (Intel), o yüzden blok adresi yüklemeden sonra yeniden yazılır. Arada
    // bu() kullanılmaz; kesmeler kapalı.
    const cpu::TabloIsaretcisi isaretci{sizeof(v.gdt) - 1, reinterpret_cast<uint64_t>(tablo)};
    cpu::gdt_yukle(&isaretci, CEKIRDEK_KOD, CEKIRDEK_VERI);
    yerel::kur(v.sira);
    cpu::tss_yukle(TSS);
}

void cekirdek_yigini_kur(uint64_t ust)
{
    yerel::Veri& v = yerel::bu();
    v.tss.rsp[0] = ust;
    v.yigin_ust = ust;
}

} // namespace gdt
