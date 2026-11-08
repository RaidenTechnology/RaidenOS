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
    SYS_DOSYA_AC,       // (yol, yol boyu, kip) -> tanıtıcı; yazan kip YET_YAZ
    SYS_DOSYA_OKU,      // (tanıtıcı, adres, boy) -> n, 0: dosya bitti
    SYS_DOSYA_YAZ,      // (tanıtıcı, adres, boy) -> boy
    SYS_DOSYA_KAPAT,    // (tanıtıcı)
    SYS_DOSYA_SIL,      // (yol, yol boyu)                   YET_YAZ
    SYS_DIZIN_OLUSTUR,  // (yol, yol boyu)                   YET_YAZ
    SYS_DIZIN_OKU,      // (yol, yol boyu, sıra, DizinGirdisi*) -> 1, 0: bitti
    SYS_DOSYA_BILGI,    // (yol, yol boyu, DizinGirdisi*)
    SYS_YAKALA_AC,      // tek sahip olur; süreç bitince bırakılır   YET_YAKALA
    SYS_YAKALA_OKU,     // (PaketBaslik*, adres, boy, ms) -> çerçeve boyu, 0: zaman aşımı  YET_YAKALA
    SYS_YAKALA_KAPAT,   //                                   YET_YAKALA
    SYS_DOSYA_KONUM,    // (tanıtıcı, konum): okuma kipi; sonu geçen okuma 0 döner
    SYS_UDP_AC,         // (ip, port) -> tanıtıcı; yalnızca o uçla konuşur   YET_AG
    SYS_UDP_GONDER,     // (tanıtıcı, adres, boy): tek paket                 YET_AG
    SYS_UDP_OKU,        // (tanıtıcı, adres, boy, ms) -> paketin boyu        YET_AG
    SYS_UDP_KAPAT,      // (tanıtıcı)                                        YET_AG
    SYS_RASTGELE,       // (adres, boy) -> boy; en çok GIRIS_CIKIS_AZAMI
    SYS_RASTGELE_KAYNAK, // -> RASTGELE_*
    SYS_AG_BILGI,       // (AgBilgi*)                                        YET_AG
    SYS_SINA,           // (SinamaIstegi*, SinamaSonucu*): hedefi izinsiz koşturur   YET_SINA
};

// Çekirdek üretecinin tohumu. ZAYIF: geçerli donanım üreteci yok, yalnız zamanlama.
enum RastgeleKaynak : long { RASTGELE_ZAYIF = 0, RASTGELE_RDRAND = 1, RASTGELE_RDSEED = 2 };

// Süreci başlatan verir (kabukta `calistir +ag ...`); varsayılan hiçbiri.
enum Yetenek : unsigned {
    YET_AG = 1u << 0,       // TCP istemcisi
    YET_TARA = 1u << 1,     // aktif port taraması; hedef yalnızca yerel ağ
    YET_YAZ = 1u << 2,      // dosya sistemine yazma; okumak herkese açık
    YET_YAKALA = 1u << 3,   // bu makineden geçen çerçeveleri görme
    YET_SINA = 1u << 4,     // programı verilen girdiyle izinsiz alt süreçte koşturma
};

enum Hata : long {
    HATA_IZIN = -1,         // yetenek yok ya da hedef izinli değil
    HATA_YOK = -2,          // böyle bir dosya ya da dizin yok
    HATA_GC = -5,           // disk hatası ya da bozuk dosya sistemi
    HATA_KESILDI = -4,      // süreç öldürülüyor
    HATA_TANITICI = -9,     // bu süreçte böyle bir bağlantı ya da dosya yok
    HATA_BELLEK = -12,      // süreç sınırı doldu ya da sistemin yedeği kaldı
    HATA_ADRES = -14,
    HATA_MESGUL = -16,      // yer yok, başka bir tarama sürüyor ya da dosya kilitli
    HATA_VAR = -17,
    HATA_DIZIN_DEGIL = -20,
    HATA_DIZIN = -21,
    HATA_DEGER = -22,
    HATA_YER = -28,         // dosya, disk ya da düğüm sınırı
    HATA_CAGRI = -38,
    HATA_DOLU = -39,        // dizin boş değil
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

enum DosyaKipi : unsigned long {
    KIP_OKU,
    KIP_YAZ,            // yoksa oluşturur, varsa kırpar
    KIP_EKLE,           // yoksa oluşturur, sonuna yazar
};

constexpr unsigned long YOL_AZAMI = 256, AD_AZAMI = 54, DOSYA_TANITICI_AZAMI = 8;

struct DizinGirdisi {
    unsigned long boy;
    unsigned char dizin, salt_okunur;
    char ad[AD_AZAMI];  // sonu sıfırlı
};

// SYS_AG_BILGI: 0 yok demektir. Makine sırasında.
struct AgBilgi {
    unsigned ip, maske, gecit, dns;
};

// SYS_YAKALA_OKU: çerçeve hedefe sığdığı kadar yazılır, boy gerçek boyudur. Zaman aşımında da
// başlık yazılır: kayip, arkasından çerçeve gelmemiş atılanlar.
struct PaketBaslik {
    unsigned long zaman_ms;
    unsigned kayip;     // bu çerçeveden önce atılan
    unsigned giden;     // 1: giden, 0: gelen
};

// SYS_SINA: hedef `/prog/<ad>` (gömülü program) ya da `.rai` betiği (rs ile). Alt süreç hiçbir
// izin almaz, terminale yazamaz ve terminalden okuyamaz; girdisi `girdi`dir, bitince satır
// okuması 0 döner. Argümanlar sıfırla ayrılır (hedefin argv[1..]'i). Çağıran, alt süreç
// bitene ya da süre dolup öldürülene dek bekler.
struct SinamaIstegi {
    const char* yol;
    unsigned long yol_boy;
    const char* arg;
    unsigned long arg_boy;
    const char* girdi;
    unsigned long girdi_boy;
    unsigned long sure_ms;
};

// OLDURULDU: süre dolmadan başkası öldürdü (kabukta `oldur`).
enum SinamaDurumu : unsigned long { SINAMA_BITTI, SINAMA_COKTU, SINAMA_ZAMAN_ASIMI, SINAMA_OLDURULDU };

constexpr unsigned long SINAMA_ARG_AZAMI = 512, SINAMA_ARG_ADET = 7, SINAMA_SURE_AZAMI = 10000, SINAMA_CIKTI = 256;

struct SinamaSonucu {
    unsigned long durum;        // SinamaDurumu
    unsigned long cikis_kodu;   // SINAMA_BITTI
    unsigned long istisna, hata_kodu, rip, adres;   // SINAMA_COKTU; adres sayfa hatasında
    unsigned long sure_ms;
    unsigned long cikti_toplam; // alt sürecin yazdığı bayt
    unsigned long cikti_boy;    // ciktiya düşen: yazılanın son SINAMA_CIKTI baytı
    char cikti[SINAMA_CIKTI];
};

// Süreç öbeği burada başlar, SYS_OBEK_BUYUT ile yukarı doğru büyür.
constexpr unsigned long OBEK_TABAN = 0x10000000000, OBEK_PARCA_AZAMI = 64ul * 1024 * 1024;

} // namespace abi
