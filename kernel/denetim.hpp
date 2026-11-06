#pragma once

#include <stdint.h>

// Denetim kaydı: güvenlik olaylarının çekirdekteki izi. Midas ileride bunu okuyacak.
//
// Kayıt bellekte, sabit boyda bir halkadır: dolunca en eski olay gider ve kaç olay gittiği
// sayılır, rapor bunu söyler. Arka arkaya gelen aynı olay tek satırda sayılır (x50): kaba
// kuvvet denemesi halkayı tek başına boşaltamaz. Sınırlar: yeniden açılışta silinir (kalıcı
// disk yok); çok sayıda farklı olay üreten süreç eski olayları halkadan atabilir (kayıp
// sayılır, olay geri gelmez); kayıt özet zinciri taşımaz, değiştirildiği kanıtlanamaz.
namespace denetim {

enum class Olay : uint8_t {
    RootGiris,      // ek: girdinin kaynağı (klavye, seri)
    RootYanlis,     // ek: kaynak; deger 1 ise satır sınırı aşıldı
    RootCikis,
    YetkiReddi,     // root olmayan kabukta izin ya da root aracı istendi; ek: ne istendi
    CagriReddi,     // süreç izni olmayan çağrı yaptı; deger: çağrı numarası
    DosyaReddi,     // süreç izni olmayan dosya işlemi yaptı; ek: yol, deger: çağrı numarası
    Cokme,          // süreç istisnayla öldü; deger: vektör, deger2: RIP
    Sinama,         // süreç SYS_SINA ile hedef koşturdu; ek: hedefin yolu
};

// Süreç kimliği 0 kabuktur. ek isteğe bağlı, ham bayttır: yazdırılırken temizlenir.
void kaydet(Olay olay, uint64_t surec, const char* ad, uint64_t deger = 0, uint64_t deger2 = 0, const char* ek = nullptr, uint32_t ek_boy = 0);

// Kabuğun "denetim" komutu: olaylar eskiden yeniye.
void listele();

void oz_sinama();

} // namespace denetim
