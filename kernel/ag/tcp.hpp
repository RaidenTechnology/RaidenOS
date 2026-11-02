#pragma once

#include <stdint.h>

// TCP istemcisi ve yarı açık port tarayıcı. Sunucu tarafı (dinleme) yok: bize
// gelen SYN, kapalı porta gelmiş gibi RST ile cevaplanır.
//
// Sadeleştirmeler, bilerek: gönderim bekle-ve-gönder (bir kerede tek kesim, ACK
// gelmeden sonraki gitmez), sıra dışı kesim saklanmaz (tekrar ACK, karşı yeniden
// yollar), TIME_WAIT yok (her bağlantı yeni kaynak port alır). Yeniden gönderim
// bloklayan çağrının içinde döner, bu yüzden arka plan görevi gerekmez.
//
// Başlangıç sıra numarası TSC'den türer ve tahmin edilebilir: çekirdekte henüz
// kriptografik üreteç yok. Ağdaki birine karşı kimlik doğrulaması sayılmaz.
namespace tcp {

enum class Sonuc { Tamam, Reddedildi, ZamanAsimi, AdresYok, AgYok, Dolu, Kapali, Iptal };

// Üç yollu el sıkışma. Tamam ise t tanıtıcıdır; kapat() ile bırakılır. En çok
// birkaç saniye bloklar. Görevden çağrılır, alım görevinden değil.
Sonuc bagla(uint32_t ip, uint16_t port, int& t);

// Bütün veri karşıya varana dek (ACK gelene dek) bloklar.
Sonuc gonder(int t, const void* veri, uint32_t boy);

// >0: okunan bayt. 0: karşı taraf kapattı, veri bitti.
constexpr int32_t OKU_ZAMAN_ASIMI = -1, OKU_KOPTU = -2;
int32_t oku(int t, void* hedef, uint32_t boy, uint32_t zaman_asimi_ms);

// FIN ile kapatır, karşıdan cevap gelmezse RST atar. t bundan sonra geçersiz.
void kapat(int t);

// Hemen bırakır: RST atar, bloklamaz. Sahibi ölen süreç için; kesmeler kapalıyken de olur.
void birak(int t);

enum class PortDurumu { Acik, Kapali, Suzgecli };

struct TaramaOzeti {
    uint32_t acik, kapali, suzgecli;
};

// Her port için yalnızca SYN gönderir, cevabı sınıflandırır: SYN-ACK açık (RST
// ile bırakılır, bağlantı kurulmaz), RST kapalı, sessizlik süzgeçli. Sonuçlar
// geldikçe bildirilir, sıra garantisi yok. Aralık ve hedef sınırı çağıranın işi.
// Aynı anda tek tarama: ötekine Dolu. iptal doğru olunca yarıda bırakır: Iptal.
using TaramaBildirimi = void (*)(void* baglam, uint16_t port, PortDurumu durum);
Sonuc tara(uint32_t hedef, uint16_t bas, uint16_t son, TaramaBildirimi bildirim, void* baglam, TaramaOzeti& ozet, const volatile bool* iptal = nullptr);

// IP katmanından: bize gelmiş bir TCP kesimi (başlık + veri), henüz denetlenmemiş.
void al(uint32_t kaynak, const uint8_t* kesim, uint32_t boy);

// Kartsız, elle kurulmuş kesimlerle durum makinesini sınar. Yanlışsa panik.
void oz_sinama();

} // namespace tcp
