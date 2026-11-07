#pragma once

#include <stdint.h>

// TLB vurusu (shootdown), SMP adım 5'in ilk parçası.
//
// invlpg yalnızca kendi çekirdeğinin TLB'sini siler. Çekirdek yarısındaki bir
// eşleme kaldırılınca başka bir çekirdek o adresi eski fiziksel sayfaya
// çevirmeyi sürdürebilir; sayfa pmm'e dönüp başkasına verilince o çekirdek
// yabancı belleğe yazar. vur() öbür ayaktaki çekirdeklere adresi bildirir
// (çekirdek başına posta kutusu + "kendim hariç herkese" IPI'si) ve hepsi
// silene kadar bekler.
//
// Kilitlenme tuzağı: vuran çekirdek bir kilit tutarken (öbek → vmm::kaldir)
// kesmesi kapalı olabilir; aynı kilidi bekleyen öbür çekirdeğin de kesmesi
// kapalıdır ve IPI'yi hiç almaz. Bu yüzden kilit bekleyen çekirdek beklerken
// posta kutusuna da bakar (kilit.hpp → bekleyeni_isle).
//
// Süreç adres alanları (alt yarı) şimdilik yalnızca açılış çekirdeğinde
// çalışıyor: CR3 değişimi zaten temizliyor, vuruş gerekmiyor.
namespace tlb {

// IPI işleyicisini kaydeder; smp::kur() AP'leri uyandırmadan önce çağırır.
void kur();

// Öbür ayaktaki çekirdeklerin TLB'sinden sanal'ı siler; döndüğünde hepsi
// silmiştir. Tek çekirdekteyken hiçbir şey yapmaz.
void vur(uint64_t sanal);

// Bu çekirdeğe gelmiş istek varsa yerine getirir. IPI işleyicisi ve kilit
// beklemesi çağırır; ucuz: istek yoksa tek okuma.
void bekleyeni_isle();

uint64_t vurus_sayisi();

} // namespace tlb
