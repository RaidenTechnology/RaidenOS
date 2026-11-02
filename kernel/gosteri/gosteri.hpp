#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// Açılış ekranı: önleyici zamanlayıcının gözle görülen kanıtı.
//
// Üstte iki kırmızı çubuk, 0 ve 1 hanelerinden dama deseniyle dolar. Her
// birini hiç vazgeçmeyen ayrı bir görev çizer: ikisi de ilerliyorsa bunu
// yalnızca önleme sağlıyor, aynı hızdalarsa paylaşım adil.
//
// Sağda terminal: seri çıktının aynası (seri::ayna_kur), imleci kalp atışıyla
// yanıp söner. Ekran darsa açılmaz. Ağ kartı varsa altında paket paneli: giden
// ve gelen her çerçevenin tek satırlık özeti.
//
// Solda 0 ve 1'lerden siyah bir karga (maske: karga.inc, tools/karga-uret.py):
// arkadan, başını sola çevirmiş. Gözünden dümdüz yukarı kırmızı bir alev
// yükselir; ara sıra başını sağa çevirip geri döner, gözünü kırpar, tüyleri
// kıpırdar, kısa glitch'ler geçirir. Hepsini üçüncü bir görev sürer: 0.75
// saniyede bir kare çizer, arada uyur, çubukların payına dokunmaz. Alev
// rüzgârsız bir DOOM ateşi:
// tamamen tamsayı (çekirdekte FPU yok).
//
// Haneler: '0' ve '1'in 6x10'luk bit eşlemleri (boot/hane.h, 8x12 hücre).
// Etiketler aynı hücreye 5x10'luk bir yazı tipiyle (yazi.inc,
// tools/yazi-uret.py): ASCII ve Türkçe harfler.
namespace gosteri {

// Ekranı siler, üst şeridi ve kargayı çizer. Görev açmaz. paket_paneli: terminalin
// altına panel açılsın (sığarsa).
void ekrani_devral(const BootFramebuffer& ekran, bool paket_paneli);

// Çubuk ve karga görevlerini başlatır. ekrani_devral()'dan sonra.
void baslat();

// Panele satır ekler; herhangi bir bağlamdan, ekrani_devral'dan önce de olur.
// Çizimi ayrı bir görev yapar: yoğun trafikte eski satırlar atlanır, ağ yolu
// beklemez. Sayaçlar yine de her paketi sayar.
void paket_ekle(bool giden, const char* ozet);

// Sağ üstteki kalp atışı karesi.
void kalp_atisi(bool yanik);

// i. çubuk görevinin açılıştan beri attığı adım (her adım bir hesap()).
uint64_t adim(int i);

// Etiketlerdeki sayıları yeniler: çubukların adım/s'si, geçiş/s, açık kalma
// süresi. Hızlar bir önceki çağrıdan bu yana; saniyede bir çağrılmalı.
void durum(uint64_t gecis_sayisi, uint64_t simdi_ms);

} // namespace gosteri
