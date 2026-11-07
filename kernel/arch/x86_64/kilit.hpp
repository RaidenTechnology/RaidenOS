#pragma once

#include <stdint.h>

#include "cpu.hpp"
#include "yerel.hpp"

// Döndürmeli kilit (spinlock), SMP adım 4.
//
// cpu::KesmesizBolge yalnızca kendi çekirdeğini durdurur; başka bir çekirdek aynı
// listeye aynı anda dokunabilir. Kilit bunu engeller: tutan bırakana kadar
// öbürleri döner (pause). Sına-sına-kur (test-and-test-and-set): bekleyen önce
// yalnızca okur (önbellek satırı paylaşımlı kalır), boş görünce xchg ile dener.
//
// Neden bilet (ticket) kilidi değil: bilet kilidi adildir ama sırayı katı verir;
// sıradaki çekirdek o an çalışmıyorsa (QEMU'nun tek iş parçacıklı TCG'si
// çekirdekleri sırayla döndürür) kilit boşta bekler, öbürleri dilimlerini dönerek
// harcar. Ölçüm: 4 çekirdekte kilit sınaması 12,8 s, 8'de 55 s. Az çekirdekte ve
// kısa bölümlerde adaletsizlik pratikte sorun değil; çok çekirdekte kuyruklu
// kilide (MCS) geçilebilir.
//
// Tek başına kullanılmaz: KilitliBolge önce kesmeleri kapatır, sonra döner.
// Ters sıra kilitlenmeye götürür: kilidi tutan görev kesilir, kesme işleyicisi
// (ya da o çekirdekte sıradaki görev) aynı kilidi ister ve sonsuza dek döner.
//
// Kural: kilit tutulurken uyunmaz, görev değiştirilmez (vazgec/bekle_ms yok).
// Aynı çekirdeğin aynı kilidi ikinci kez istemesi kilitlenmedir: panik
// (çökme dökümü sürerken hariç: döküm, kilidi tutarken çöken kodun kilidinden
// geçebilmeli).
namespace tlb { void bekleyeni_isle(); }    // tlb.hpp; kilit beklerken posta kutusu

namespace kilit {

// cokme.cpp: bu çekirdek döküm yazıyorsa true.
bool cokme_suruyor();
// cokme.cpp: başka bir çekirdek döküm yazıyorsa bu çekirdeği durdurur (dönmez);
// yoksa hemen döner. Çöken çekirdeğin bıraktığı kilidi bekleyen ya da yarım
// kalmış bir yapıya kilitsiz dalacak olan çekirdek böylece yerinde durur.
void cokuyorsa_dur();
[[noreturn]] void ayni_cekirdek(const char* ad);

class Kilit {
public:
    explicit constexpr Kilit(const char* ad) : ad_(ad) {}
    Kilit(const Kilit&) = delete;
    Kilit& operator=(const Kilit&) = delete;

    // Kesmeler kapalıyken çağrılır. Döküm sürerken kendi tuttuğu kilitte false
    // (alınmadı, bırakılmayacak).
    bool al()
    {
        const uint32_t ben = yerel::bu().sira + 1;
        if (__atomic_load_n(&sahip_, __ATOMIC_RELAXED) == ben) {
            if (cokme_suruyor()) return false;
            ayni_cekirdek(ad_);
        }
        // Döküm sürerken kilit başka bir çekirdekte kalmış olabilir (o çekirdek
        // durmuş ya da kendisi çöküyor): bilet almadan, sınırlı bekle ve geç.
        // Yarım kalmış bir yapıya dokunmak dökümü hiç yazamamaktan iyidir.
        if (cokme_suruyor()) {
            for (uint32_t i = 0; i < 10000000 && tutuluyor(); i++) __asm__ volatile("pause");
            return false;
        }
        for (;;) {
            if (!__atomic_exchange_n(&tutulu_, 1, __ATOMIC_ACQUIRE)) break;
            // Kesme kapalı bekliyoruz: IPI gelmez. Tutan çekirdek bir TLB vurusu
            // içinde bizi bekliyor olabilir (tlb.hpp): posta kutusuna bak. Ya da
            // kilidi tutarken çökmüştür: durdurma IPI'si de gelmez, kendimiz dururuz.
            while (__atomic_load_n(&tutulu_, __ATOMIC_RELAXED)) {
                tlb::bekleyeni_isle();
                cokuyorsa_dur();
                __asm__ volatile("pause");
            }
        }
        __atomic_store_n(&sahip_, ben, __ATOMIC_RELAXED);
        return true;
    }

    void birak()
    {
        __atomic_store_n(&sahip_, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&tutulu_, 0, __ATOMIC_RELEASE);
    }

    bool tutuluyor() const { return __atomic_load_n(&tutulu_, __ATOMIC_ACQUIRE); }

private:
    const char* ad_;
    uint32_t tutulu_ = 0;       // 1 = biri içeride
    uint32_t sahip_ = 0;        // tutan çekirdeğin sirası + 1; 0 = kimse
};

// Kesmeleri kapat, kilidi al; yıkıcı ters sırayla bırakır.
class KilitliBolge {
public:
    explicit KilitliBolge(Kilit& k) : k_(k), alindi_(k.al()) {}
    ~KilitliBolge() { if (alindi_) k_.birak(); }
    KilitliBolge(const KilitliBolge&) = delete;
    KilitliBolge& operator=(const KilitliBolge&) = delete;

private:
    cpu::KesmesizBolge bolge_;  // önce kurulur, en son yıkılır
    Kilit& k_;
    bool alindi_;
};

} // namespace kilit
