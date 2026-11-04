#pragma once

#include <stdint.h>

// DHCP istemcisi (RFC 2131): adresi, maskeyi, geçidi ve DNS sunucusunu ağdan alır, kira
// yarılanınca yeniler, süre dolunca adresi bırakır.
//
// Cevap güvenilmezdir: kimliği ya da donanım adresi tutmayan, seçeneği paketten taşan yok
// sayılır. Geniş maske tehlikelidir: "yerel ağ" denetimlerini bütün internete açar, bu yüzden
// /8'den genişi reddedilir. DHCP'nin kendisinde kimlik doğrulama yoktur: aynı ağdaki sahte
// sunucu geçerli bir cevapla adres ve DNS dayatabilir. Sunucu `ag` komutunda görünür.
// Adres kullanılmadan önce ARP ile yoklanmaz.
namespace dhcp {

// ag::kur()'dan: görevi başlatır.
void kur();

// Alım görevinden: 67'den 68'e gelen UDP kesimi. Adres alınmadan önce de gelir.
void gelen(uint32_t kaynak, uint32_t hedef, const uint8_t* kesim, uint32_t n);

// Kiranın sunucusu ve kalan süresi; kira yoksa arama durumu.
void durum_yaz();

// Gerçek kartı kullanmadan çözümleme ve geçerlilik yollarını sınar. Yanlışsa panik.
void oz_sinama();

} // namespace dhcp
