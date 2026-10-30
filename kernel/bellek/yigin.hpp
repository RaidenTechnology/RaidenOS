#pragma once

#include <stdint.h>

// Çekirdek iş parçacığı yığınları. Her yığın kendi 64 KiB'lık sanal
// yuvasının TEPESİNE eşlenir; yuvanın geri kalanı eşlenmemiş kalır:
//
//   yuva tabanı                                      yuva tabanı + 64 KiB
//   | eşlenmemiş: koruma bölgesi    | eşli yığın (RW, NX)      |
//                                   alt                        ust = ilk rsp
//
// Taşan yığın alttaki komşu yığını ezemez, koruma bölgesine çarpar: #PF,
// CPU hata çerçevesini taşmış yığına itemeyince #DF (IST1 yığınında) ve
// çökme dökümü hangi yığının taştığını söyler. Koruma tek sayfa değil,
// yuvanın kalanı: büyük bir yerel dizi tek sayfanın üstünden atlayabilirdi.
namespace yigin {

constexpr uint64_t TABAN       = 0xFFFFE00000000000;   // öbeğin (obek::SON) hemen ardı
constexpr uint64_t YUVA        = 64 * 1024;
constexpr uint64_t YUVA_SAYISI = 4096;                  // 256 MiB sanal alan
constexpr uint64_t SON         = TABAN + YUVA * YUVA_SAYISI;
constexpr uint64_t VARSAYILAN  = 16 * 1024;
constexpr uint64_t AZAMI       = YUVA - 4096;           // en az bir sayfa koruma kalsın

struct Yigin {
    uint64_t alt;   // eşli ilk bayt
    uint64_t ust;   // eşli son baytın bir ötesi: iş parçacığının ilk rsp'si
};

// boyut sayfaya yuvarlanır; 0 < boyut <= AZAMI olmalı.
// Bellek ya da boş yuva kalmadıysa {0, 0}.
Yigin ayir(uint64_t boyut = VARSAYILAN);

// ayir()'ın verdiği yığının aynısı olmalı; değilse ya da zaten bırakıldıysa panik.
void birak(const Yigin& y);

// Bir adres yığın bölgesinin neresinde? Yalnızca kendi kayıtlarına bakar,
// sayfa tablosuna dokunmaz: çökme dökümünün içinden çağrılması güvenli.
enum class Konum {
    DISARIDA,   // yığın bölgesinde değil
    YIGIN,      // verilmiş bir yığının eşli kısmı (y doldurulur)
    KORUMA,     // verilmiş bir yığının koruma bölgesi: taşma (y doldurulur)
    BOS_YUVA,   // kimseye verilmemiş yuva: bırakılmış yığına erişim olabilir
};
Konum konum(uint64_t adres, Yigin& y);

uint64_t verilen();     // şu an verilmiş yığın sayısı

// Farklı boyutlarda yığınlar ayırır, baştan sona yazar, koruma bölgelerinin
// eşlenmediğini ve yığınların örtüşmediğini doğrular, hepsini geri bırakır.
void oz_sinama();

} // namespace yigin
