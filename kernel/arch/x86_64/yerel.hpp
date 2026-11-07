#pragma once

#include <stddef.h>
#include <stdint.h>

// Çekirdek başına veri (SMP adım 3). Her işlemcinin kendi bloğu var; çekirdekte
// (halka 0) GS_BASE o bloğu gösterir, gs:0 bloğun kendi adresidir.
//
// Halka 3'e inerken swapgs blok adresini KERNEL_GS_BASE'e saklar, sürecin
// GS tabanını (hep 0) geri koyar; syscall ve halka 3'ten gelen kesme girişte
// yine swapgs ile geri alır. Kullanıcı `mov ..., %gs` ile yalnızca kendi
// tabanını değiştirebilir: GDT'deki kullanıcı tanımlayıcılarının tabanı 0 ve
// CR4.FSGSBASE kapalı (wrgsbase yok), yani sürecin tabanı her zaman 0 kalır
// ve görev değişiminde saklanacak bir şey yoktur.
namespace yerel {

constexpr int AZAMI = 8;    // acpi::CEKIRDEK_AZAMI ile aynı (smp.cpp denetler)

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

struct alignas(64) Veri {
    Veri* oz;                   // gs:0  — bu() bunu okur
    uint64_t kullanici_rsp;     // gs:8  — syscall.S: çekirdek yığınına geçerken
    uint64_t yigin_ust;         // gs:16 — syscall.S: şu anki görevin çekirdek yığını
    uint32_t sira;              // 0 = açılış işlemcisi (BSP)
    uint32_t apic;
    void* simdiki;              // gorev.cpp: bu çekirdekte çalışan görev
    volatile uint64_t tik;      // bu çekirdeğin zamanlayıcı kesmesi sayısı
    bool ayakta;                // IPI alabilir (tlb vurusu hedefi); smp.cpp açar
    uint32_t tlb_var;           // tlb.cpp posta kutusu: 1 = tlb_adres silinmeli
    uint64_t tlb_adres;
    alignas(16) uint64_t gdt[7];
    Tss tss;
    alignas(16) uint8_t cift_hata_yigini[16 * 1024];   // IST1: asıl yığın bozuk olabilir
};
static_assert(offsetof(Veri, oz) == 0);
static_assert(offsetof(Veri, kullanici_rsp) == 8);
static_assert(offsetof(Veri, yigin_ust) == 16);

// Bu çekirdeğin bloğu. Yalnızca halka 0'da ve kur()'dan sonra geçerli.
inline Veri& bu()
{
    Veri* v;
    __asm__ volatile("movq %%gs:0, %0" : "=r"(v));
    return *v;
}

// sira'nın bloğunu bu çekirdeğe bağlar: GS_BASE = blok, KERNEL_GS_BASE = 0.
// cekirdek_main'in ilk işi (seri ve görev kodu bile bu()'ya dokunabilir);
// AP'de smp_ap_giris'in.
void kur(uint32_t sira);

Veri& al(uint32_t sira);

// Çökme yolunun ilk işi: GS_BASE bir çekirdek bloğunu göstermiyorsa (syscall ile
// swapgs arasına düşen bir NMI/#DF ya da bozuk bir giriş yolu) bu() sayfa hatası
// verir ve döküm kendini sonsuza dek yeniden başlatırdı. Önce KERNEL_GS_BASE'i
// dener (swapgs eksik kalmışsa blok oradadır), o da değilse 0. bloğa bağlanır.
// Bir şey düzelttiyse true.
bool onar();
uint64_t gs_tabani();       // bu çekirdeğin GS_BASE MSR'ı (öz sınama)

} // namespace yerel
