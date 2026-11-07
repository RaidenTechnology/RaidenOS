#include "gdt.hpp"
#include "cpu.hpp"

// syscall.S okur: syscall TSS'e bakmaz, yığını kendimiz yükleriz.
extern "C" {
uint64_t cekirdek_yigin_ust = 0;
}

namespace gdt {

namespace {

struct [[gnu::packed]] Tss {
    uint32_t _ayrilmis0;
    uint64_t rsp[3];        // halka 0–2'ye geçişte yüklenecek yığınlar
    uint64_t _ayrilmis1;
    uint64_t ist[7];        // IST1–IST7
    uint64_t _ayrilmis2;
    uint16_t _ayrilmis3;
    uint16_t iopb;          // G/Ç izin haritasının ofseti; boyut = "harita yok"
};
static_assert(sizeof(Tss) == 104);

// Erişim baytı ve bayraklar, Intel SDM Cilt 3, 3.4.5:
//   9A = var, DPL0, kod, oku/çalıştır     F A = aynısı DPL3
//   92 = var, DPL0, veri, oku/yaz         F 2 = aynısı DPL3
//   A (bayrak) = 4 KiB ayrıntı + L (64 bit kod)   C = 4 KiB + 32 bit (veri için önemsiz)
constexpr uint64_t BOS             = 0;
constexpr uint64_t KOD_HALKA0      = 0x00AF9A000000FFFF;
constexpr uint64_t VERI_HALKA0     = 0x00CF92000000FFFF;
constexpr uint64_t VERI_HALKA3     = 0x00CFF2000000FFFF;
constexpr uint64_t KOD_HALKA3      = 0x00AFFA000000FFFF;

alignas(16) uint64_t tablo[7];
Tss tss;

// Çift hata kendi yığınında çalışır: asıl yığın bozuk olabilir.
alignas(16) uint8_t cift_hata_yigini[16 * 1024];

} // namespace

void kur()
{
    tablo[0] = BOS;
    tablo[1] = KOD_HALKA0;
    tablo[2] = VERI_HALKA0;
    tablo[3] = VERI_HALKA3;
    tablo[4] = KOD_HALKA3;

    tss.iopb = sizeof(Tss);
    tss.ist[IST_CIFT_HATA - 1] = reinterpret_cast<uint64_t>(cift_hata_yigini + sizeof(cift_hata_yigini));

    // TSS tanımlayıcısı 64 bit modda iki girdi kaplar: taban 64 bit.
    const uint64_t taban = reinterpret_cast<uint64_t>(&tss);
    const uint64_t sinir = sizeof(Tss) - 1;
    tablo[5] = (sinir & 0xFFFF)
             | ((taban & 0xFFFFFF) << 16)
             | (0x89ULL << 40)                  // var, DPL0, tip 9 = boşta 64 bit TSS
             | (((sinir >> 16) & 0xF) << 48)
             | (((taban >> 24) & 0xFF) << 56);
    tablo[6] = taban >> 32;

    const cpu::TabloIsaretcisi isaretci{sizeof(tablo) - 1, reinterpret_cast<uint64_t>(tablo)};
    cpu::gdt_yukle(&isaretci, CEKIRDEK_KOD, CEKIRDEK_VERI);
    cpu::tss_yukle(TSS);
}

void ap_yukle()
{
    const cpu::TabloIsaretcisi isaretci{sizeof(tablo) - 1, reinterpret_cast<uint64_t>(tablo)};
    cpu::gdt_yukle(&isaretci, CEKIRDEK_KOD, CEKIRDEK_VERI);
}

void cekirdek_yigini_kur(uint64_t ust)
{
    tss.rsp[0] = ust;
    cekirdek_yigin_ust = ust;
}

} // namespace gdt
