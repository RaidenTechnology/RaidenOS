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
namespace gorev {

using Islev = void (*)(void* arg);

// Açılış akışını "ana" görev yapar ve önlemeyi açar. zaman::kur()'dan sonra.
void kur();

// Yeni görev; hemen HAZIR olur, ilk dilimini sırası gelince alır.
// Görev işlevinden dönünce biter, yığını bir sonraki geçişte geri verilir.
// Bellek ya da yığın yuvası kalmadıysa 0, yoksa görev kimliği.
uint64_t olustur(const char* ad, Islev islev, void* arg);

// Sıradaki hazır göreve geç; başka hazır görev yoksa hemen false döner.
// kur()'dan önce de çağrılabilir (hiçbir şey yapmaz).
bool vazgec();

// Çalışan görevi TSC uyanma_tsc'ye kadar uyut: o sürede sıra hiç ona gelmez.
// Vakti gelince zamanlayıcı kesmesi onu HAZIR yapar; kimse hazır değilse
// işlemci hlt'te bekler. Erken dönmez ama bir tik ve (onle_mi'ye göre) bir
// dilim kadar geç dönebilir. kur()'dan önce hiçbir şey yapmaz, false döner.
bool uyu(uint64_t uyanma_tsc);

// Uyuyan görevi vakti gelmeden HAZIR yapar (aygıt kesmesinden güvenli);
// çalışanı kesmez, sırasını bekler. Uyumuyorsa hiçbir şey yapmaz.
void durt(uint64_t kimlik);

// Zamanlayıcı kesmesinden, EOI'den sonra çağrılır (kesmeler kapalı).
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
uint64_t gecis_sayisi();            // açılıştan beri bağlam değişimi

// İşbirlikçi (vazgeçen), inatçı (hiç vazgeçmeyen) ve uyuyan görevlerle
// sıranın, önlemenin, uykunun ve yığın geri dönüşünün çalıştığını doğrular.
void oz_sinama();

} // namespace gorev
