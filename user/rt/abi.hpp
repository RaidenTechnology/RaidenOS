#pragma once

namespace abi {

enum Cagri : long {
    SYS_CIKIS,
    SYS_YAZ,
    SYS_UYU,
    SYS_SAAT,
    SYS_KIMLIK,
    SYS_YETENEK,
    SYS_TCP_BAGLA,
    SYS_TCP_GONDER,
    SYS_TCP_OKU,
    SYS_TCP_KAPAT,
    SYS_TARA,
    SYS_OBEK_BUYUT,
    SYS_SATIR_OKU,
    SYS_DOSYA_AC,
    SYS_DOSYA_OKU,
    SYS_DOSYA_YAZ,
    SYS_DOSYA_KAPAT,
    SYS_DOSYA_SIL,
    SYS_DIZIN_OLUSTUR,
    SYS_DIZIN_OKU,
    SYS_DOSYA_BILGI,
    SYS_YAKALA_AC,
    SYS_YAKALA_OKU,
    SYS_YAKALA_KAPAT,
    SYS_DOSYA_KONUM,
    SYS_UDP_AC,
    SYS_UDP_GONDER,
    SYS_UDP_OKU,
    SYS_UDP_KAPAT,
    SYS_RASTGELE,
    SYS_RASTGELE_KAYNAK,
    SYS_AG_BILGI,
    SYS_SINA,
    SYS_PENCERE_AC,
    SYS_PENCERE_CIZ,
    SYS_PENCERE_KAPAT,
    SYS_TCP_DINLE,
    SYS_TCP_KABUL,
    SYS_TCP_DINLE_KAPAT,
    SYS_DENETIM_EKLE,
    SYS_PENCERE_OLAY,
    SYS_DOSYA_ADLANDIR,
    SYS_DOSYA_TASI,
    SYS_BELGE_AC,
    SYS_CALISTIR,
    SYS_CALISTIR_OKU,
    SYS_CALISTIR_DURDUR,
    SYS_TARIH,
    SYS_KART_AC,
    SYS_KART_YAZ,
    SYS_KART_OKU,
    SYS_KART_KAPAT,
    SYS_CALISTIR_YAZ,
    SYS_SUREC_OKU,
    SYS_OLDUR,
    SYS_KATALOG_OKU,
    SYS_AYGIT_OKU,
    SYS_KART_DURUM,
    SYS_DENETIM_OKU,
    SYS_AG_DURUM,
    SYS_PING,
    SYS_PENCERE_LISTE,
    SYS_PENCERE_YONET,
    SYS_ROOT_BIRAK,
    SYS_ROOT_GIR,
    SYS_ROOT_DURUM,
    SYS_KABUK_SATIR,
    SYS_BASLAT,
};
enum RastgeleKaynak : long { RASTGELE_ZAYIF = 0, RASTGELE_RDRAND = 1, RASTGELE_RDSEED = 2 };
enum Yetenek : unsigned {
    YET_AG = 1u << 0,
    YET_TARA = 1u << 1,
    YET_YAZ = 1u << 2,
    YET_YAKALA = 1u << 3,
    YET_SINA = 1u << 4,
    YET_DENETIM = 1u << 5,
    YET_EKRAN = 1u << 6,
    YET_DINLE = 1u << 7,
    YET_KART = 1u << 8,
    YET_OLDUR = 1u << 9,
    YET_OTURUM = 1u << 10,
    YET_KABUK = 1u << 11,
};
enum Hata : long {
    HATA_IZIN = -1,
    HATA_YOK = -2,
    HATA_GC = -5,
    HATA_KESILDI = -4,
    HATA_TANITICI = -9,
    HATA_BELLEK = -12,
    HATA_ROOT = -13,
    HATA_ADRES = -14,
    HATA_MESGUL = -16,
    HATA_VAR = -17,
    HATA_AYGIT = -18,
    HATA_DIZIN_DEGIL = -20,
    HATA_DIZIN = -21,
    HATA_DEGER = -22,
    HATA_YER = -28,
    HATA_CAGRI = -38,
    HATA_DOLU = -39,
    HATA_AG_YOK = -100,
    HATA_KOPTU = -104,
    HATA_KAPALI = -107,
    HATA_ZAMAN_ASIMI = -110,
    HATA_REDDEDILDI = -111,
    HATA_ADRES_YOK = -113,
};
enum PortDurumu : unsigned char {
    PORT_TARANMADI,
    PORT_ACIK,
    PORT_KAPALI,
    PORT_SUZGECLI,
};
constexpr unsigned long TARA_AZAMI_PORT = 1024, GIRIS_CIKIS_AZAMI = 4096, DENETIM_AZAMI = 48 * 1024;
enum DosyaKipi : unsigned long {
    KIP_OKU,
    KIP_YAZ,
    KIP_EKLE,
};
constexpr unsigned long YOL_AZAMI = 256, AD_AZAMI = 54, DOSYA_TANITICI_AZAMI = 8;
struct DizinGirdisi {
    unsigned long boy;
    unsigned char dizin, salt_okunur;
    char ad[AD_AZAMI];
    unsigned long zaman;
};
struct AgBilgi {
    unsigned ip, maske, gecit, dns;
};
struct PaketBaslik {
    unsigned long zaman_ms;
    unsigned kayip;
    unsigned giden;
};
struct SinamaIstegi {
    const char* yol;
    unsigned long yol_boy;
    const char* arg;
    unsigned long arg_boy;
    const char* girdi;
    unsigned long girdi_boy;
    unsigned long sure_ms;
};
enum SinamaDurumu : unsigned long { SINAMA_BITTI, SINAMA_COKTU, SINAMA_ZAMAN_ASIMI, SINAMA_OLDURULDU };
constexpr unsigned long SINAMA_ARG_AZAMI = 512, SINAMA_ARG_ADET = 7, SINAMA_SURE_AZAMI = 10000, SINAMA_CIKTI = 256;
enum CalismaDurumu : unsigned long { CALISMA_SURUYOR, CALISMA_BITTI, CALISMA_COKTU, CALISMA_DURDURULDU };
constexpr unsigned long CALISTIR_HATA_AYIKLA = 1;
constexpr unsigned long SUREC_AD_AZAMI = 32, SUREC_OLUM_AZAMI = 48;
enum SurecDurumu : unsigned char { SUREC_CALISIYOR = 1, SUREC_BITTI, SUREC_OLDURULDU, SUREC_COKTU };
struct SurecBilgisi {
    unsigned long kimlik, cikis_kodu;
    unsigned yetenek;
    unsigned char durum, sinanan, toplanacak, oluyor;
    char ad[SUREC_AD_AZAMI];
    char olum[SUREC_OLUM_AZAMI];
};
enum KatalogTuru : unsigned long { KATALOG_SINAMA, KATALOG_ELF, KATALOG_DIL };
struct KatalogGirdisi {
    char ad[SUREC_AD_AZAMI];
    char uzantilar[32];
    char calistirici[16];
    char durum[64];
    unsigned char varsayilan;
};
enum AygitTuru : unsigned long { AYGIT_FARE, AYGIT_KLAVYE, AYGIT_IMLEC };
struct KartDurumu {
    unsigned long alinan, gonderilen, halkada, tasan, donanim;
    unsigned char var, acik;
};
constexpr unsigned long ARP_AZAMI = 16;
struct AgDurumu {
    unsigned long dhcp_kalan, alinan, alinan_bayt, gonderilen, gonderilen_bayt, dusen;
    unsigned ip, maske, gecit, dns, dhcp_sunucu, arp_adet;
    unsigned arp_ip[ARP_AZAMI];
    unsigned char arp_mac[ARP_AZAMI][6];
    unsigned char mac[6], kart, dhcp_var;
};
constexpr unsigned long PING_AZAMI_MS = 5000;
struct PingCevabi {
    unsigned long sure_us;
    unsigned ttl;
};
struct AygitDurumu {
    long x, y, tekerlek;
    unsigned long adet, kayip;
    unsigned olu;
    unsigned char var, dugmeler, num, caps, kaydirma, led_onay, led_maske;
};
struct CalismaSonucu {
    unsigned long durum;
    unsigned long cikis_kodu;
};
struct SinamaSonucu {
    unsigned long durum;
    unsigned long cikis_kodu;
    unsigned long istisna, hata_kodu, rip, adres;
    unsigned long sure_ms;
    unsigned long cikti_toplam;
    unsigned long cikti_boy;
    char cikti[SINAMA_CIKTI];
};
constexpr unsigned long DENETIM_METIN_AZAMI = 128, DENETIM_JETON_AZAMI = 16, DENETIM_JETON_MS = 250;
constexpr unsigned long PENCERE_SUREC_AZAMI = 2, PENCERE_KENAR_AZAMI = 2048, PENCERE_OLAY_AZAMI = 16, PENCERE_BEKLE_AZAMI_MS = 60000;
enum OlayTuru : unsigned { OLAY_TIK = 1, OLAY_TEKERLEK = 2, OLAY_TUS = 3, OLAY_BOYUT = 4 };
constexpr unsigned long PENCERE_BOYUTLANIR = 1ul << 32;
enum OlayDugme : unsigned { DUGME_SOL = 1, DUGME_SAG = 2, DUGME_ORTA = 4 };
enum OlayTus : unsigned { TUS_F5 = 0x3F, TUS_F9 = 0x43, TUS_F10 = 0x44, TUS_F11 = 0x57, TUS_BAS = 0x147, TUS_YUKARI = 0x148, TUS_SAYFA_YUKARI = 0x149, TUS_SOL = 0x14B, TUS_SAG = 0x14D, TUS_SON = 0x14F, TUS_ASAGI = 0x150, TUS_SAYFA_ASAGI = 0x151, TUS_SIL = 0x153 };
enum OlayDegistirici : unsigned { DEGIS_SHIFT = 1, DEGIS_CTRL = 2, DEGIS_ALT = 4 };
struct PencereOlayi {
    unsigned tur;
    int x, y;
    int deger;
    unsigned tus, degistirici;
};
constexpr unsigned long PAROLA_AZAMI = 2048;
enum RootDurumu : long { ROOT_ACIK = 1, ROOT_VARSAYILAN = 2 };
constexpr unsigned long PENCERE_LISTE_AZAMI = 8, PENCERE_BASLIK_AZAMI = 24, PENCERE_KONUM_AZAMI = 100000;
enum PencereIslemi : unsigned long { YONET_AC, YONET_KAPAT, YONET_TASI, YONET_ONE, YONET_KUCULT, YONET_BUYUT };
enum PencereDurumu : unsigned { PD_ODAK = 1, PD_KALICI = 2, PD_GIZLI = 4, PD_BUYUK = 8, PD_BOYUTLANIR = 16 };
struct PencereBilgisi {
    unsigned long no, sahip;
    int x, y;
    unsigned g, v, durum;
    char baslik[PENCERE_BASLIK_AZAMI];
};
constexpr unsigned long KABUK_SATIR_AZAMI = 512;
enum SatirKaynagi : unsigned { KAYNAK_SERI, KAYNAK_KLAVYE };
struct KabukSatiri {
    unsigned kaynak, boy;
    unsigned satir[KABUK_SATIR_AZAMI];
};
enum BaslatBayragi : unsigned { BASLAT_ON_PLAN = 1, BASLAT_GECICI = 2, BASLAT_GIZLI = 4, BASLAT_TEKIL = 8, BASLAT_KOMUT = 16 };
constexpr unsigned long BASLAT_ARG_AZAMI = 2048, BASLAT_ARG_ADET = 16;
struct BaslatIstegi {
    const char* program;
    unsigned long program_boy;
    const char* arg;
    unsigned long arg_boy;
    unsigned yetenek, bayrak;
    unsigned long sure_ms;
};
struct IzinAdi {
    const char* ad;
    unsigned bit;
};
constexpr IzinAdi IZIN_ADLARI[] = {{"+ag", YET_AG}, {"+tara", YET_TARA}, {"+yaz", YET_YAZ}, {"+yakala", YET_YAKALA}, {"+sina", YET_SINA}, {"+denetim", YET_DENETIM}, {"+ekran", YET_EKRAN}, {"+dinle", YET_DINLE}, {"+kart", YET_KART}, {"+oldur", YET_OLDUR}, {"+oturum", YET_OTURUM}};
constexpr unsigned long OBEK_TABAN = 0x10000000000, OBEK_PARCA_AZAMI = 64ul * 1024 * 1024;

}
