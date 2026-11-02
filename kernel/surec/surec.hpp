#pragma once

#include <stdint.h>

// Süreçler: halka 3'te, kendi adres alanında çalışan programlar.
//
// Süreç, bir çekirdek görevinin (gorev.hpp) üstünde durur: her sürecin kendi
// çekirdek yığını vardır, zamanlayıcı onu öteki görevler gibi sıraya koyar.
// Görev gec()'te adres alanını ve TSS'in rsp0'ını değiştirir.
//
// Çekirdek belleği sürece kapalıdır (U/S biti); süreç işaretçisi çekirdekte
// asla doğrudan okunmaz: sayfa tablosu yürünür, kopya HHDM üzerinden yapılır.
// Bu yüzden kötü işaretçi çekirdekte sayfa hatası üretemez, hata kodu döner.
//
// Süreç istisnası çekirdeği düşürmez: süreç sonlandırılır, belleği geri alınır.
//
// Dosya sistemi ve ELF yükleyici gelene dek programlar çekirdek imajında gömülü
// (programlar.S). Yetenek (capability) tabanlı izin henüz yok: her süreç bütün
// sistem çağrılarını yapabilir.
namespace surec {

// syscall MSR'larını açar, FPU'yu sürece kapatır (durumu saklanmıyor, süreçler
// arasında sızardı), işlemcide varsa SMEP/SMAP/UMIP'i açar. gorev::kur()'dan sonra.
void kur();

// Gömülü programı başlatır. Süreç kimliği; program yoksa ya da yer/bellek
// kalmadıysa 0.
uint64_t baslat(const char* program);

// Sonlanması için işaretler ve uyuyorsa uyandırır; süreç sırası gelince ölür.
bool oldur(uint64_t kimlik);

// Bu ada sahip ilk yaşayan süreç; yoksa 0.
uint64_t ada_gore_bul(const char* ad);

// En çok zaman_asimi_ms bekler; süreç bittiyse true.
bool bitmesini_bekle(uint64_t kimlik, uint32_t zaman_asimi_ms);

void programlari_yaz();
void listele();

// Kesmeden (cs halka 3 ise): halka 3 istisnası, süreci sonlandırır, dönmez.
struct KesmeBilgisi {
    uint64_t vektor, hata_kodu, rip, rsp;
};
[[noreturn]] void istisna(const KesmeBilgisi& b);

// Halka 3'e dönmeden hemen önce: öldürülmüş süreç burada biter.
void donus_denetimi();

// Her kaçış yolunu (çekirdeği okuma, ayrıcalıklı komut, W^X, kötü işaretçi, kötü
// yığın) gerçek bir süreçle sınar; ayrıca aynı adresin süreçler arasında ayrı
// olduğunu, sonsuz döngünün önlendiğini, belleğin geri döndüğünü. Yanlışsa panik.
void oz_sinama();

} // namespace surec
