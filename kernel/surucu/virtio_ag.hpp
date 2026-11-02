#pragma once

#include <stdint.h>

// virtio-net: QEMU'nun sanal ağ kartı (virtio 1.0, PCI üzerinden). Gerçek bir
// kartın sürücüsü de aynı şekli alır: halkaya tampon ver, kesme gelince al.
//
// Kartla iki kuyruk üzerinden konuşulur (alım 0, gönderim 1). Bir kuyruk üç
// paylaşımlı dizidir: tampon tanımları, sürücünün karta verdikleri (avail) ve
// kartın işini bitirdikleri (used). Kart tamponlara doğrudan yazar (DMA);
// paket gelince MSI-X kesmesi alım görevini dürter.
namespace virtio_ag {

using Alici = void (*)(const uint8_t* cerceve, uint32_t uzunluk);

struct Sayac {
    uint64_t alinan, alinan_bayt, gonderilen, gonderilen_bayt, dusen;
};

// Kartı arar ve kurar, alım görevini başlatır. pci::kur() ve gorev::kur()'dan
// sonra. Kart yoksa bunu seriye yazar ve false döner.
bool kur();

bool var_mi();
const uint8_t* mac();                   // 6 bayt; yalnızca kart varken

// Gelen her Ethernet çerçevesi için alım görevinden çağrılır. Tampon yalnızca
// çağrı boyunca geçerli. nullptr: kimse dinlemiyor.
void alici_kur(Alici a);

// İzleme noktası: giden ve gelen her çerçeve için çağrılır (paket paneli). Hızlı
// olmalı: gönderimde kesmesiz bölgede çağrılır. kur()'dan önce de kurulabilir.
using Izleyici = void (*)(bool giden, const uint8_t* cerceve, uint32_t uzunluk);
void izleyici_kur(Izleyici i);

// Bir Ethernet çerçevesini kopyalayıp kuyruğa koyar. Kuyruk doluysa ya da
// çerçeve fazla büyükse false (dusen sayılır). Her görevden çağrılabilir.
bool gonder(const void* cerceve, uint32_t uzunluk);

Sayac sayac();

// Son kesmenin TSC'si. Alım görevi sırasını beklerken geçen süre buna girmez:
// gidiş-dönüş ölçümü zamanlayıcıyı değil ağı ölçsün diye.
uint64_t son_kesme_tsc();

// Geçidin (QEMU kullanıcı ağı, 10.0.2.2) MAC'ini ARP ile sorar: paketin karta
// gidip cevabın kesmeyle döndüğünü uçtan uca sınar. Cevap yoksa bunu yazar;
// hata değildir (kablo takılı olmayabilir). Kart yoksa bir şey yapmaz.
void oz_sinama();

} // namespace virtio_ag
