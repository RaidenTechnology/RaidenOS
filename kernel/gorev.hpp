#pragma once

#include <stdint.h>

// Görevler (çekirdek iş parçacıkları) ve önleyici zamanlayıcı.
//
// Her görevin kendi korumalı yığını (yigin.hpp) ve kaydedilmiş bir rsp'si
// var; bağlam değiştirme (baglam.S) yalnızca çağrılanın sakladığı altı
// yazmacı taşır. Görevler bir halkada sıralanır, sıra döner (round-robin):
//   - görev vazgec() ile kendisi bırakabilir,
//   - bırakmazsa zamanlayıcı kesmesi dilimi dolunca onu keser (önleme).
// Dilim tikle değil TSC ile ölçülür: sanal makinede tikler kaybolabiliyor.
//
// Açılış akışı da bir görevdir ("ana", kimlik 1): kendi yığını giris.S'teki
// açılış yığını, hiç bitmez; halkada her zaman en az o vardır.
//
// Çok çekirdek (SMP adım 5b): her çekirdeğin kendi halkası ve kilidi var, AP'lerin
// açılış akışı da kendi halkasının kök görevidir ("bosta"). Görev yaratıldığı
// halkada kalır, çekirdekler arasında göç etmez. olustur() yaratanın
// çekirdeğine koyar: sürücüler, kabuk ve süreçler BSP'de kalır, tek çekirdek
// varsayımları (KesmesizBolge ile korunan yapılar) bozulmaz. Başka çekirdekte
// çalışacak görev olustur_cekirdekte() ile açıkça istenir ve yalnızca
// çekirdekler arası kilitli yapılara (öbek, yığın, vmm, pmm, seri donanımı)
// dokunmalı.
namespace gorev {

using Islev = void (*)(void* arg);

// Açılış akışını "ana" görev yapar ve önlemeyi açar. zaman::kur()'dan sonra.
void kur();

// AP'de, kendi zamanlayıcısı başlamadan önce: açılış akışını o çekirdeğin kök
// görevi yapar. Bundan sonra o çekirdeğe görev konabilir.
void ap_kur();

// Kök görevin boşta döngüsü için: hazır görev varsa ona geçer, yoksa bir kesme
// (tik ya da dürtme IPI'si) gelene kadar hlt'te bekler.
void bosta_bekle();

// Yeni görev; hemen HAZIR olur, ilk dilimini sırası gelince alır.
// Görev işlevinden dönünce biter, yığını bir sonraki geçişte geri verilir.
// Bellek ya da yığın yuvası kalmadıysa 0, yoksa görev kimliği.
uint64_t olustur(const char* ad, Islev islev, void* arg);

// Aynısı, sira'lı çekirdeğin (yerel::Veri sırası) halkasına. O çekirdek hlt'te
// bekliyorsa IPI ile dürtülür. Çekirdek yoksa ya da kurulmadıysa 0.
uint64_t olustur_cekirdekte(const char* ad, Islev islev, void* arg, uint32_t sira);

// Sıradaki hazır göreve geç; başka hazır görev yoksa hemen false döner.
// kur()'dan önce de çağrılabilir (hiçbir şey yapmaz).
bool vazgec();

// Çalışan görevi TSC uyanma_tsc'ye kadar uyut: o sürede sıra hiç ona gelmez.
// Vakti gelince zamanlayıcı kesmesi onu HAZIR yapar; kimse hazır değilse
// işlemci hlt'te bekler. Erken dönmez ama bir tik ve (onle_mi'ye göre) bir
// dilim kadar geç dönebilir. kur()'dan önce hiçbir şey yapmaz, false döner.
bool uyu(uint64_t uyanma_tsc);

// Uyuyan görevi vakti gelmeden HAZIR yapar (aygıt kesmesinden güvenli);
// çalışanı kesmez, sırasını bekler. Uyumuyorsa hiçbir şey yapmaz. Görev başka
// bir çekirdekteyse ve o çekirdek hlt'teyse onu IPI ile dürter.
void durt(uint64_t kimlik);

// Bu çekirdekteki görevi sıranın başına alır, çalışanın dilimini bitirir: sonraki tikte
// (~1 ms) çalışır. Kısa aygıt beklemelerinden dönen görevler için; dilimi hemen kullanıp
// yeniden uyuyacak olanlar dışında kullanılmamalı, yoksa ötekiler aç kalır.
void durt_oncelikli(uint64_t kimlik);

// Zamanlayıcı kesmesinden, EOI'den sonra çağrılır (kesmeler kapalı); her
// çekirdek kendi halkası için.
void tik();

// Çalışan görevin adres alanını değiştirir (CR3). Görev bundan sonra her
// sırası geldiğinde bu alanda çalışır. Süreçler için; yeni görev çekirdektedir.
void alan_kur(uint64_t kok);

// Çalışan görev FPU/SSE kullanacak: durumu bu 16 hizalı, 512 baytlık alanda
// saklanır, her geçişte kaydedilip yüklenir (alan hazırlanmış olmalı; hemen
// yüklenir). nullptr: bıraktı. Çekirdek görevleri kullanmaz; onlarda TS açıktır.
void fpu_kur(void* alan);

bool yasiyor_mu(uint64_t kimlik);   // bitmemiş bir görev mi?
const char* simdiki_ad();           // kur()'dan önce nullptr
uint64_t simdiki_kimlik();
uint64_t gecis_sayisi();            // açılıştan beri bağlam değişimi, bütün çekirdekler

// İşbirlikçi (vazgeçen), inatçı (hiç vazgeçmeyen) ve uyuyan görevlerle
// sıranın, önlemenin, uykunun ve yığın geri dönüşünün çalıştığını doğrular.
void oz_sinama();

} // namespace gorev
