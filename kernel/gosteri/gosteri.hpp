#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// Açılış ekranı: önleyici zamanlayıcının gözle görülen kanıtı.
//
// Üstte iki kırmızı çubuk, 0 ve 1 hanelerinden dama deseniyle dolar. Her
// birini hiç vazgeçmeyen ayrı bir görev çizer: ikisi de ilerliyorsa bunu
// yalnızca önleme sağlıyor, aynı hızdalarsa paylaşım adil.
//
// Altta 0 ve 1'lerden siyah bir karga (maske: karga.inc, tools/karga-uret.py):
// arkadan, başını sola çevirmiş. Gözünden dümdüz yukarı yükselen kırmızı
// alev üçüncü bir görev; 0.75 saniyede bir kare çizer, arada uyur, çubukların
// payına dokunmaz. Alev rüzgârsız bir DOOM ateşi: tamamen tamsayı
// (çekirdekte FPU yok).
//
// Yazı tipi yok: yalnızca '0' ve '1'in 6x10'luk bit eşlemleri (8x12 hücre).
namespace gosteri {

// Ekranı siler, üst şeridi ve kargayı çizer. Görev açmaz.
void ekrani_devral(const BootFramebuffer& ekran);

// Çubuk ve alev görevlerini başlatır. ekrani_devral()'dan sonra.
void baslat();

// Sağ üstteki kalp atışı karesi.
void kalp_atisi(bool yanik);

// i. çubuk görevinin açılıştan beri attığı adım (her adım bir hesap()).
uint64_t adim(int i);

} // namespace gosteri
