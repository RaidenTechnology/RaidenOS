// Çıktı süzgecini baytlarıyla sınar: geçerli UTF-8 geçer, terminali bozabilecek her şey
// nokta olur. Bir de arka plandaki süreç terminal girdisini okuyamamalı.
#include "../rt/raiden.hpp"

extern "C" long ana(long, char**)
{
    // Kabuğun istemi ve yankısı bitsin: uzun satır araya girilmeden çıksın.
    raiden::uyu(500);
    // kaçış | C1 U+009B | fazla uzun '/' | yarım | vekil çift | U+10FFFF üstü | tek devam | ğ | ┌ | 4 bayt
    static const char dizi[] = "yazi_sinama: a\x1b[2Jb|\xC2\x9B|\xC0\xAF|\xC4|\xED\xA0\x80|\xF4\x90\x80\x80|\x80|\xC4\x9F|\xE2\x94\x8C|\xF0\x9F\x90\xA6|";
    raiden::yaz(dizi, sizeof dizi - 1);
    // Parça sınırına denk gelen harf: 511. ve 512. bayt tek harf olmalı (çekirdek 512'lik okur).
    static char uzun[600];
    for (auto& c : uzun) c = ' ';
    uzun[0] = '\n';
    uzun[511] = static_cast<char>(0xC4);
    uzun[512] = static_cast<char>(0x9F);
    uzun[599] = '\n';
    raiden::yaz(uzun, sizeof uzun);
    char t[8];
    if (raiden::satir_oku(t, sizeof t) == raiden::HATA_IZIN) raiden::yaz("yazi_sinama: izin yok\n");
    return 0;
}
