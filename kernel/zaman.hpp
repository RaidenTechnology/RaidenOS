#pragma once

#include <stdint.h>

// Zaman: APIC zamanlayıcısından gelen periyodik tik ve TSC.
//
// Tik zamanlayıcının (scheduler) kalp atışı olacak: her tikte "sıradaki
// süreç kim?" sorusu sorulur. Süre ise tikten değil TSC'den ölçülür: QEMU
// Windows'ta 1 kHz tikin ~dörtte birini kaybediyor (ev sahibi zamanlayıcısı
// geç uyanınca kaçan tikler birleşir). TSC hızı PIT'e karşı ölçülür.
namespace zaman {

// Saniyedeki tik. 1000: 1 ms çözünürlük, zamanlayıcı dilimleri için bol.
// Bedeli saniyede 1000 kesme; boşta güç tüketimini artırır (Linux'un
// "tickless" çekirdeği bu yüzden boşta tiki durdurur). 250 Hz'de QEMU hiç
// tik kaybetmiyor; dilim ayrıntısı gerekmezse oraya inilebilir.
constexpr uint32_t HZ = 1000;

// APIC zamanlayıcısını ve TSC'yi PIT'e karşı ölçer, periyodik tiki başlatır.
// apic::kur()'dan sonra; kesmeleri açmak çağıranın işi.
void kur();

// Gelen tik kesmesi sayısı. Süre ölçmek için DEĞİL (sanal makinede tik
// kaybolur); süre için ms().
uint64_t tik();
uint64_t tsc_hz();

// AP'de: kendi APIC zamanlayıcısını BSP'nin ölçtüğü aynı hızla başlatır
// (çekirdeklerin APIC sayacı aynı veri yolu saatinden).
void ap_kur();

// zaman::kur()'dan beri geçen milisaniye (TSC'den).
uint64_t ms();

// Kesmeler açıkken çağrılmalı; beklerken işlemci hlt ile uyur.
void bekle_ms(uint64_t sure);

// Kesmeler açıkken: tik akışını ve bekle_ms'i PIT'in bağımsız ölçümüyle sınar.
void oz_sinama();

#if defined(RAIDEN_TEST_KESMEPANIK)
// Test: bundan sonraki 50. tikte işleyici panik eder. Açılıştan sayılan sabit
// bir tik numarası öz sınamalar uzayınca testin dışına kayıyordu.
void kesmede_panik_kur();
#endif

} // namespace zaman
