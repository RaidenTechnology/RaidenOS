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
// Dosya sistemi gelene dek programlar çekirdek imajında gömülü: C++ olanlar ELF
// (user/programlar/), çekirdek sınamaları ham kod (programlar.S).
//
// Yetkiyi başlatan verir, program istemez (abi::Yetenek); süreç sonradan
// yükseltemez. Ağ bağlantıları sürece aittir: başkasının tanıtıcısı reddedilir,
// süreç nasıl biterse bitsin bağlantıları kapanır.
namespace surec {

// syscall MSR'larını ve SSE'yi açar (durum süreç başına, boş başlar), işlemcide
// varsa SMEP/SMAP/UMIP'i açar. gorev::kur()'dan sonra.
void kur();

// Gömülü programı başlatır; argv[0] programın adıdır, arg ötekileri. Süreç
// kimliği; program yoksa, geçersizse ya da yer/bellek kalmadıysa 0.
uint64_t baslat(const char* program, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr);

// Ön plan: terminali tek süreç tutar. Başlatılınca kabuk istem yazmaz, Enter'la biten
// satırlar sürecin SYS_SATIR_OKU'suna gider; bitince satır görevi kabuğa döner.
// on_plan_kimlik süreç ölse de on_plan_birak çağrılana dek durur: istem kaçmasın.
uint64_t baslat_on_plan(const char* program, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr);
uint64_t on_plan_kimlik();
bool on_plan_yasiyor();
void on_plan_birak();
bool on_plan_satir(const char* metin, uint32_t boy);     // yer yoksa false; '\n' eklenir
void on_plan_girdi_bitti();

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
