#pragma once

#include <stddef.h>
#include <stdint.h>

// Çekirdek öbeği (heap): değişken boyutlu bellek. operator new/delete ve
// ileride RaidenScript VM'in bütün nesneleri buradan gelir.
//
// Kendi sanal bölgesi var; sayfalar pmm'den alınıp vmm ile eşlenir:
//
//   ≤ 2048 bayt  boy sınıfları (16, 32 … 2048). Her sınıf 16 KiB'lık
//                dilimlerden (slab) parça dağıtır; dilimin başında başlık.
//   > 2048 bayt  kendi sayfaları; ardında eşlenmemiş 16 KiB'lık bir boşluk,
//                taşan yazı sessizce komşuyu ezmek yerine sayfa hatası verir.
//
// Hata yakalama (güvenlik odaklı bir sistemin öbeği sessiz kalmamalı):
//   - Çift bırakma, öbek dışı ya da nesne ortasını gösteren işaretçi: panik.
//   - Bırakılan nesne 0xDF ile "zehirlenir"; yeniden verilirken zehir bozuksa
//     birisi bırakılmış belleğe yazmış demektir (use-after-free): panik.
//   - Boşalan dilimler ve büyük nesneler eşlemeden çıkarılıp pmm'e döner;
//     bırakılmış büyük nesneye erişim sayfa hatasıdır.
namespace obek {

constexpr uint64_t TABAN = 0xFFFFC00000000000;
constexpr uint64_t SON   = 0xFFFFE00000000000;

// Boyut 0 ise 1 sayılır. Bellek bittiyse nullptr. Dönen adres 16 bayt hizalı.
void* ayir(size_t boyut);

// nullptr bırakmak serbest (C'deki free gibi).
void birak(void* p);

// Şu anda öbeğe eşlenmiş sayfa sayısı (dilim + büyük nesne).
uint64_t eslenen_sayfa();

// Karışık boyutlarla ayırıp yazar, örtüşme olmadığını doğrular, hepsini
// bırakır ve bütün sayfaların pmm'e döndüğünü denetler.
void oz_sinama();

} // namespace obek
