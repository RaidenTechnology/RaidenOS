#pragma once

#include <stdint.h>

// virtio-blk: QEMU'nun sanal diski (virtio 1.0, PCI). Tek kuyruk, aynı anda tek
// istek: üç tanımlık zincir (başlık, veri, durum baytı), biten istek MSI-X ile
// bekleyen görevi dürter. Veri tek sayfalık DMA tamponundan geçer; uzun istekler
// 8 sektörlük parçalara bölünür.
//
// Kesmeler açık, görev bağlamından çağrılır (bekleme uyuyarak geçer). Aygıt 5 s
// içinde yanıtlamazsa disk kullanım dışı kalır: geç gelen DMA, yeniden kullanılan
// tamponu ezmesin.
namespace virtio_disk {

constexpr uint32_t SEKTOR = 512;

// Diski arar ve kurar. Yoksa bunu seriye yazar ve false döner; disk zorunlu değil.
bool kur();

bool var_mi();
uint64_t sektor_sayisi();
bool salt_okunur();

// false: sınır dışı istek, salt okunur disk ya da aygıt hatası.
bool oku(uint64_t lba, uint32_t adet, void* hedef);
bool yaz(uint64_t lba, uint32_t adet, const void* kaynak);

// Yazılanları kalıcı ortama indirir. Aygıt önbelleksizse zaten inmiştir.
bool bosalt();

// Salt okuma sınaması her diskte; yazma sınaması yalnızca ilk sektöründe
// sınama imzası taşıyan diskte (kullanıcının diski ezilmesin).
void oz_sinama();

} // namespace virtio_disk
