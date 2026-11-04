// Yetenek denetiminin sınaması. Çekirdek öz sınaması ağ kartı kurulmadan önce,
// beş izin bileşimiyle çalıştırır; argüman hangi izinleri beklediğini söyler.
// Çıkış kodu tutmayan adımın numarası.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

const char salt[8] = "degisme";
uint8_t durum[TARA_AZAMI_PORT + 1];

constexpr uint64_t YEREL = 0x0A000202, UZAK = 0x08080808;     // 10.0.2.2, 8.8.8.8
constexpr uint64_t CEKIRDEK = 0xFFFFFFFF80000000;

} // namespace

extern "C" long ana(long argc, char** argv)
{
    if (argc != 2) return 1;
    const bool ag = ayni(argv[1], "ag") || ayni(argv[1], "ikisi");
    const bool tara_izni = ayni(argv[1], "tara") || ayni(argv[1], "ikisi");
    const bool yakala_izni = ayni(argv[1], "yakala");
    if (yetenekler() != ((ag ? YET_AG : 0) | (tara_izni ? YET_TARA : 0) | (yakala_izni ? YET_YAKALA : 0))) return 2;

    if (!ag) {
        // İzin denetimi her şeyden önce: geçersiz argüman bile aynı cevabı alır.
        if (tcp_bagla(YEREL, 80) != HATA_IZIN) return 3;
        if (tcp_bagla(YEREL, 0) != HATA_IZIN) return 4;
        if (tcp_gonder(0, durum, 1) != HATA_IZIN) return 5;
        if (tcp_oku(0, durum, 1, 0) != HATA_IZIN) return 6;
        if (tcp_kapat(0) != HATA_IZIN) return 7;
        if (udp_ac(YEREL, 53) != HATA_IZIN) return 80;
        if (udp_ac(YEREL, 0) != HATA_IZIN) return 81;
        if (udp_gonder(0, durum, 1) != HATA_IZIN) return 82;
        if (udp_oku(0, durum, 1, 0) != HATA_IZIN) return 83;
        if (udp_kapat(0) != HATA_IZIN) return 84;
    } else {
        // Süreç bağlantı açmadı: hiçbir tanıtıcı onun değil.
        const long taniticilar[] = {-1, 0, 1, 3, 4, 31, 32, 99};
        for (long t : taniticilar) {
            if (tcp_gonder(t, durum, 1) != HATA_TANITICI) return 10;
            if (tcp_oku(t, durum, 1, 0) != HATA_TANITICI) return 11;
            if (tcp_kapat(t) != HATA_TANITICI) return 12;
        }
        if (tcp_bagla(YEREL, 0) != HATA_DEGER) return 13;
        if (tcp_bagla(YEREL, 70000) != HATA_DEGER) return 14;
        if (tcp_bagla(1ull << 32, 80) != HATA_DEGER) return 15;
        // Çekirdek öz sınaması ağ kurulmadan çalışır.
        if (tcp_bagla(YEREL, 80) != HATA_AG_YOK) return 16;

        for (long t : taniticilar) {
            if (udp_gonder(t, durum, 1) != HATA_TANITICI) return 90;
            if (udp_oku(t, durum, 1, 0) != HATA_TANITICI) return 91;
            if (udp_kapat(t) != HATA_TANITICI) return 92;
        }
        if (udp_ac(YEREL, 0) != HATA_DEGER) return 93;
        if (udp_ac(YEREL, 70000) != HATA_DEGER) return 94;
        if (udp_ac(1ull << 32, 53) != HATA_DEGER) return 95;
        // Sekiz yuva: önceki koşunun bıraktığı da bitişte kapanmış olmalı.
        long yuvalar[8];
        for (long& y : yuvalar) {
            y = udp_ac(YEREL, 53);
            if (y < 0) return 96;
        }
        if (udp_ac(YEREL, 53) != HATA_MESGUL) return 97;
        const long u = yuvalar[0];
        if (udp_gonder(u, durum, 1473) != HATA_DEGER) return 98;
        if (udp_gonder(u, reinterpret_cast<void*>(CEKIRDEK), 1) != HATA_ADRES) return 99;
        if (udp_gonder(u, durum, 1) != HATA_AG_YOK) return 100;
        if (udp_oku(u, durum, 1, 0) != HATA_ZAMAN_ASIMI) return 101;
        if (udp_oku(u, durum, GIRIS_CIKIS_AZAMI + 1, 0) != HATA_DEGER) return 102;
        if (udp_oku(u, durum, 1, 3600001) != HATA_DEGER) return 103;
        if (udp_oku(u, const_cast<char*>(salt), 1, 0) != HATA_ADRES) return 104;
        if (udp_oku(u, reinterpret_cast<void*>(CEKIRDEK), 1, 0) != HATA_ADRES) return 105;
        if (udp_kapat(u) != 0) return 106;
        if (udp_kapat(u) != HATA_TANITICI) return 107;
        // Kalanları kapatmadan çıkar: bitir bırakmalı.
    }

    AgBilgi bilgi;
    if (ag) {
        if (ag_bilgi(&bilgi) != 0) return 120;
        if (ag_bilgi(nullptr) != HATA_ADRES) return 121;
        if (ag_bilgi(reinterpret_cast<AgBilgi*>(CEKIRDEK)) != HATA_ADRES) return 122;
    } else if (ag_bilgi(&bilgi) != HATA_IZIN) {
        return 123;
    }

    if (!tara_izni) {
        if (tara(YEREL, 80, 80, durum) != HATA_IZIN) return 20;
        if (tara(UZAK, 0, 99999, nullptr) != HATA_IZIN) return 21;
    } else {
        if (tara(UZAK, 80, 80, durum) != HATA_IZIN) return 22;      // yerel ağ dışı
        if (tara(YEREL, 0, 80, durum) != HATA_DEGER) return 23;
        if (tara(YEREL, 80, 70, durum) != HATA_DEGER) return 24;
        if (tara(YEREL, 1, 70000, durum) != HATA_DEGER) return 25;
        if (tara(YEREL, 1, TARA_AZAMI_PORT + 1, durum) != HATA_DEGER) return 26;
        // Çekirdek süreç belleğine HHDM'den yazar, sayfa izni orada işlemez:
        // salt okunur hedefi kendisi reddetmeli.
        if (tara(YEREL, 80, 80, const_cast<char*>(salt)) != HATA_ADRES) return 27;
        if (tara(YEREL, 80, 80, reinterpret_cast<void*>(CEKIRDEK)) != HATA_ADRES) return 28;
        if (tara(YEREL, 80, 80, nullptr) != HATA_ADRES) return 29;
        if (tara(YEREL, 80, 80, durum) != HATA_AG_YOK) return 30;
    }

    PaketBaslik b;
    if (!yakala_izni) {
        if (yakala_ac() != HATA_IZIN) return 50;
        if (yakala_oku(&b, durum, 1, 0) != HATA_IZIN) return 51;
        if (yakala_oku(nullptr, nullptr, 99999, 0) != HATA_IZIN) return 52;
        if (yakala_kapat() != HATA_IZIN) return 53;
    } else {
        // Açmadan önce bu sürecin değil; kapattıktan sonra da.
        if (yakala_oku(&b, durum, 1, 0) != HATA_TANITICI) return 60;
        if (yakala_kapat() != HATA_TANITICI) return 61;
        if (yakala_ac() != 0) return 62;
        if (yakala_ac() != 0) return 63;
        if (yakala_oku(&b, durum, 1, 0) != 0) return 64;
        if (yakala_oku(&b, durum, GIRIS_CIKIS_AZAMI + 1, 0) != HATA_DEGER) return 65;
        if (yakala_oku(&b, durum, 1, 3600001) != HATA_DEGER) return 66;
        if (yakala_oku(nullptr, durum, 1, 0) != HATA_ADRES) return 67;
        if (yakala_oku(&b, const_cast<char*>(salt), 1, 0) != HATA_ADRES) return 68;
        if (yakala_oku(reinterpret_cast<PaketBaslik*>(CEKIRDEK), durum, 1, 0) != HATA_ADRES) return 69;
        if (yakala_oku(&b, reinterpret_cast<void*>(CEKIRDEK), 1, 0) != HATA_ADRES) return 70;
        if (yakala_kapat() != 0) return 71;
        if (yakala_kapat() != HATA_TANITICI) return 72;
        // Kapatmadan çıkar: bitir bırakmalı, sonraki koşu yeniden açar.
        if (yakala_ac() != 0) return 73;
    }
    // Rastgele üreteç yetenek istemez; adres ve boy denetimi yine çekirdekte.
    char rast[64] = {};
    if (rastgele(rast, sizeof rast) != sizeof rast) return 110;
    bool bos = true;
    for (char c : rast) if (c) bos = false;
    if (bos) return 111;
    if (rastgele(rast, 0) != 0) return 112;
    if (rastgele(nullptr, 1) != HATA_ADRES) return 113;
    if (rastgele(const_cast<char*>(salt), 1) != HATA_ADRES) return 114;
    if (rastgele(reinterpret_cast<void*>(CEKIRDEK), 1) != HATA_ADRES) return 115;
    if (rastgele(rast, GIRIS_CIKIS_AZAMI + 1) != HATA_DEGER) return 116;
    // Çekirdek parça parça üretir: uzun isteğin sonu da dolmalı.
    static char uzun[GIRIS_CIKIS_AZAMI];
    if (rastgele(uzun, sizeof uzun) != sizeof uzun) return 118;
    bos = true;
    for (uint64_t i = sizeof uzun - 64; i < sizeof uzun; i++) if (uzun[i]) bos = false;
    if (bos) return 119;
    const long kaynak = rastgele_kaynak();
    if (kaynak != RASTGELE_ZAYIF && kaynak != RASTGELE_RDRAND && kaynak != RASTGELE_RDSEED) return 117;
    return salt[0] == 'd' ? 0 : 40;
}
