#pragma once

// Çekirdek ile kullanıcı programlarının ortak sözleşmesi: tek kaynak, ikisi de
// bunu derler. Hata sayıları Linux'la aynı, tanıdık olsun diye.
//
// Çağrı: rax numara, rdi rsi rdx r10 argüman, rax sonuç (negatifse hata).
namespace abi {

enum Cagri : long {
    SYS_CIKIS,
    SYS_YAZ,            // (adres, boy)
    SYS_UYU,            // (ms)
    SYS_SAAT,
    SYS_KIMLIK,
    SYS_YETENEK,        // sürecin yetenek maskesi; yükselten çağrı yoktur
    SYS_TCP_BAGLA,      // (ip, port) -> tanıtıcı            YET_AG
    SYS_TCP_GONDER,     // (tanıtıcı, adres, boy) -> boy     YET_AG
    SYS_TCP_OKU,        // (tanıtıcı, adres, boy, ms) -> n, 0: karşı kapattı   YET_AG
    SYS_TCP_KAPAT,      // (tanıtıcı)                        YET_AG
    SYS_TARA,           // (ip, ilk port, son port, durum dizisi) -> port sayısı   YET_TARA
    SYS_OBEK_BUYUT,     // (sayfa katı bayt) -> eski son; 0 yalnızca sonu sorar
    SYS_SATIR_OKU,      // (adres, boy) -> n, 0: girdi bitti. Yalnızca ön plan süreci
};

// Süreci başlatan verir (kabukta `calistir +ag ...`); varsayılan hiçbiri.
enum Yetenek : unsigned {
    YET_AG = 1u << 0,       // TCP istemcisi
    YET_TARA = 1u << 1,     // aktif port taraması; hedef yalnızca yerel ağ
};

enum Hata : long {
    HATA_IZIN = -1,         // yetenek yok ya da hedef izinli değil
    HATA_KESILDI = -4,      // süreç öldürülüyor
    HATA_TANITICI = -9,     // bu süreçte böyle bir bağlantı yok
    HATA_BELLEK = -12,      // süreç sınırı doldu ya da sistemin yedeği kaldı
    HATA_ADRES = -14,
    HATA_MESGUL = -16,      // yer yok ya da başka bir tarama sürüyor
    HATA_DEGER = -22,
    HATA_CAGRI = -38,
    HATA_AG_YOK = -100,
    HATA_KOPTU = -104,
    HATA_KAPALI = -107,
    HATA_ZAMAN_ASIMI = -110,
    HATA_REDDEDILDI = -111,
    HATA_ADRES_YOK = -113,
};

// SYS_TARA'nın durum dizisinde her port için bir bayt.
enum PortDurumu : unsigned char {
    PORT_TARANMADI,
    PORT_ACIK,
    PORT_KAPALI,
    PORT_SUZGECLI,
};

constexpr unsigned long TARA_AZAMI_PORT = 1024, GIRIS_CIKIS_AZAMI = 4096;

// Süreç öbeği burada başlar, SYS_OBEK_BUYUT ile yukarı doğru büyür.
constexpr unsigned long OBEK_TABAN = 0x10000000000, OBEK_PARCA_AZAMI = 64ul * 1024 * 1024;

} // namespace abi
