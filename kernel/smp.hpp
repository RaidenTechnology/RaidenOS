#pragma once

#include <stdint.h>

#include "../boot/bootinfo.h"

// Çok çekirdek (SMP), adım 1–2: işlemci listesi ve uygulama işlemcilerini
// (AP) uyandırma.
//
// MADT'deki her açık işlemci bir yerel APIC kimliğidir. Açılışı yapan işlemci
// (BSP) dışındakiler INIT–SIPI–SIPI ile uyandırılır: trambolin.S onları
// 16 bitten 64 bite çıkarır, smp_ap_giris BSP'nin kontrol yazmaçlarını, PAT'ını,
// GDT'sini ve IDT'sini yükler, yerel APIC'ini açar ve "ayaktayım" der.
//
// Adım 3: her çekirdeğin kendi bloğu (yerel.hpp: gs tabanı, GDT, TSS, çift hata
// yığını, simdiki) var. AP'ler henüz görev almaz: kendi APIC zamanlayıcılarıyla
// tik sayıp hlt'te beklerler. Görev alabilmeleri için sıradaki adımlar gerekli
// (README, SMP): paylaşılan yapılar için döndürmeli kilit, görev dağıtımı.
namespace smp {

// surec::kur()'dan sonra: AP'ler BSP'nin SON CR4/EFER'ini (SMEP, SMAP, SCE…)
// kopyalar. Kesmeler açık olmalı (INIT sonrası 10 ms uyunarak beklenir).
void kur(const BootInfo& bi);

// Ayakta olan çekirdek sayısı (BSP dahil).
int ayakta();

// Her AP'nin kendi ölçtüğü kimlik ve yazmaçları BSP'ninkilerle karşılaştırır.
void oz_sinama();

} // namespace smp
