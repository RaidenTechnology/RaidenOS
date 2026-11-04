#include "yakala.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"
#include "../zaman.hpp"

namespace yakala {

namespace {

constexpr uint32_t HALKA_BOY = 64;

Cerceve halka[HALKA_BOY];
uint32_t bas = 0, adet = 0, atilan = 0;
uint64_t sahibi = 0;

void bosalt()
{
    bas = 0;
    adet = 0;
    atilan = 0;
}

} // namespace

bool ac(uint64_t sahip)
{
    cpu::KesmesizBolge bolge;
    if (sahibi && sahibi != sahip) return false;
    bosalt();
    sahibi = sahip;
    return true;
}

void kapat(uint64_t sahip)
{
    cpu::KesmesizBolge bolge;
    if (sahibi != sahip) return;
    sahibi = 0;
    bosalt();
}

bool sahip_mi(uint64_t sahip)
{
    cpu::KesmesizBolge bolge;
    return sahip && sahibi == sahip;
}

void ekle(bool giden, const uint8_t* cerceve, uint32_t boy)
{
    cpu::KesmesizBolge bolge;
    if (!sahibi) return;
    if (adet == HALKA_BOY || boy > CERCEVE_AZAMI) {
        atilan++;
        return;
    }
    Cerceve& c = halka[(bas + adet) % HALKA_BOY];
    c.zaman_ms = zaman::ms();
    c.boy = static_cast<uint16_t>(boy);
    c.giden = giden;
    c.onceki_kayip = atilan;
    atilan = 0;
    for (uint32_t i = 0; i < boy; i++) c.veri[i] = cerceve[i];
    adet++;
}

bool al(uint64_t sahip, Cerceve& c, uint32_t& kayip)
{
    cpu::KesmesizBolge bolge;
    kayip = 0;
    if (sahibi != sahip) return false;
    if (!adet) {
        kayip = atilan;
        atilan = 0;
        return false;
    }
    const Cerceve& k = halka[bas];
    c.zaman_ms = k.zaman_ms;
    c.boy = k.boy;
    c.giden = k.giden;
    for (uint32_t i = 0; i < k.boy; i++) c.veri[i] = k.veri[i];
    bas = (bas + 1) % HALKA_BOY;
    adet--;
    kayip = k.onceki_kayip;
    return true;
}

void oz_sinama()
{
    int durum = 0;
    const auto sina = [&durum](bool iyi, const char* neden) {
        durum++;
        if (!iyi) cokme::panik(neden);
    };
    static Cerceve c;
    static uint8_t veri[CERCEVE_AZAMI + 1];
    uint32_t kayip = 99;

    ekle(true, veri, 60);
    sina(!sahip_mi(0), "yakala: sahipsiz halka sahipli sayildi");
    sina(ac(7), "yakala: bos halka acilmadi");
    sina(!al(7, c, kayip), "yakala: sahipsizken gelen cerceve kaydedildi");
    sina(!ac(8), "yakala: ikinci sahip kabul edildi");
    sina(sahip_mi(7) && !sahip_mi(8), "yakala: sahip yanlis");
    kapat(8);
    sina(sahip_mi(7), "yakala: baskasi kapatti");

    // Sırayla, içeriğiyle; en büyük çerçeve sığar, fazlası atılır.
    for (uint32_t i = 0; i < HALKA_BOY; i++) {
        veri[0] = static_cast<uint8_t>(i);
        veri[CERCEVE_AZAMI - 1] = static_cast<uint8_t>(i + 1);
        ekle(i % 2, veri, CERCEVE_AZAMI);
    }
    ekle(true, veri, 60);
    ekle(false, veri, CERCEVE_AZAMI + 1);
    sina(!al(8, c, kayip), "yakala: baskasi okudu");
    for (uint32_t i = 0; i < HALKA_BOY; i++) {
        sina(al(7, c, kayip), "yakala: cerceve eksik");
        sina(c.boy == CERCEVE_AZAMI && c.veri[0] == i && c.veri[CERCEVE_AZAMI - 1] == static_cast<uint8_t>(i + 1), "yakala: icerik yanlis");
        sina(c.giden == static_cast<bool>(i % 2), "yakala: yon yanlis");
        sina(kayip == 0, "yakala: kayip, atilanlardan once gelen cercevede bildirildi");
    }

    // Sarmadan sonra da sıra doğru; atılanlar arkalarından gelen çerçeveyle bir kez söylenir.
    for (uint32_t i = 0; i < 3; i++) {
        veri[0] = static_cast<uint8_t>(0x40 + i);
        ekle(false, veri, 14);
    }
    sina(al(7, c, kayip) && c.veri[0] == 0x40 && c.boy == 14, "yakala: sarma yanlis");
    sina(kayip == 2, "yakala: kayip sayisi yanlis");
    sina(al(7, c, kayip) && c.veri[0] == 0x41 && kayip == 0, "yakala: kayip iki kez bildirildi");
    sina(al(7, c, kayip) && c.veri[0] == 0x42 && !al(7, c, kayip) && kayip == 0, "yakala: halka bosalmadi");

    // Arkasından çerçeve gelmeyen atılanlar boş halkada bir kez söylenir; sahip değişince eskisi görünmez.
    for (uint32_t i = 0; i <= HALKA_BOY; i++) ekle(false, veri, 14);
    while (al(7, c, kayip)) {}
    sina(kayip == 1, "yakala: sondaki kayip bildirilmedi");
    sina(!al(7, c, kayip) && kayip == 0, "yakala: sondaki kayip iki kez bildirildi");
    sina(!al(8, c, kayip) && kayip == 0, "yakala: baskasi kayip okudu");
    ekle(false, veri, 14);
    kapat(7);
    sina(!sahip_mi(7) && !al(7, c, kayip), "yakala: kapanmadi");
    sina(ac(8) && !al(8, c, kayip), "yakala: eski sahibin cercevesi kaldi");
    kapat(8);

    seri::yaz("yakala oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(durum));
    seri::yaz(" durum dogru.\n");
}

} // namespace yakala
