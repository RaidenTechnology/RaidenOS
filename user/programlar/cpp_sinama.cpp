#include "../rt/raiden.hpp"

namespace {

int veri = 41;
int bos[2048];
const char metin[] = "C++ ve ELF, halka 3'te calisiyor\n";
volatile double d = 1.5;
char liste[raiden::DENETIM_AZAMI];

bool takvim(uint64_t sn, uint32_t yil, uint32_t ay, uint32_t gun, uint32_t saat, uint32_t dakika, uint32_t saniye)
{
    const raiden::Takvim t = raiden::takvim_coz(sn);
    return t.yil == yil && t.ay == ay && t.gun == gun && t.saat == saat && t.dakika == dakika && t.saniye == saniye;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (veri != 41) return 1;
    veri++;
    if (veri != 42) return 2;
    if (bos[0] || bos[2047]) return 3;
    bos[2047] = 7;
    if (bos[2047] != 7) return 4;
    if (d * d + 2 != 4.25) return 5;
    if (argc < 1 || !raiden::ayni(argv[0], "cpp_sinama") || argv[argc]) return 6;
    if (argc == 3 && (!raiden::ayni(argv[1], "bir") || !raiden::ayni(argv[2], "iki"))) return 7;
    const bool tek = argc == 2 && (raiden::ayni(argv[1], "ekran") || raiden::ayni(argv[1], "denetim") || raiden::ayni(argv[1], "ag") || raiden::ayni(argv[1], "oturum"));
    if (argc != 1 && argc != 3 && !tek) return 8;
    const long yet = raiden::yetenekler();
    const bool ekran = yet & raiden::YET_EKRAN, denetim = yet & raiden::YET_DENETIM, ag = yet & raiden::YET_AG;
    if (raiden::yaz(reinterpret_cast<const void*>(0xFFFFFFFF80000000), 8) != raiden::HATA_ADRES) return 9;
    if (!takvim(0, 1970, 1, 1, 0, 0, 0) || !takvim(951865205, 2000, 2, 29, 23, 0, 5)) return 10;
    if (!takvim(4107587696, 2100, 3, 1, 12, 34, 56) || !takvim(946684799, 1999, 12, 31, 23, 59, 59)) return 11;
    raiden::KatalogGirdisi g;
    if (raiden::katalog_oku(raiden::KATALOG_DIL + 1, 0, &g) != raiden::HATA_DEGER) return 12;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 0, reinterpret_cast<raiden::KatalogGirdisi*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 13;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 0, &g) != 1 || !g.varsayilan || !raiden::ayni(g.calistirici, "rs") || raiden::katalog_oku(raiden::KATALOG_DIL, 1, &g) != 1 || g.varsayilan) return 14;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 9, &g) != 0 || raiden::katalog_oku(raiden::KATALOG_SINAMA, 1000, &g) != 0 || raiden::katalog_oku(raiden::KATALOG_ELF, 1000, &g) != 0) return 15;
    uint64_t sinama = 0;
    while (raiden::katalog_oku(raiden::KATALOG_SINAMA, sinama, &g) == 1 && g.ad[0]) sinama++;
    if (sinama != 28 || raiden::katalog_oku(raiden::KATALOG_SINAMA, sinama, &g) != 0) return 16;
    raiden::AygitDurumu a;
    if (!ekran && raiden::aygit_oku(raiden::AYGIT_FARE, &a) != raiden::HATA_IZIN) return 17;
    if (ekran && raiden::aygit_oku(raiden::AYGIT_IMLEC + 1, &a) != raiden::HATA_DEGER) return 18;
    if (ekran && raiden::aygit_oku(raiden::AYGIT_KLAVYE, reinterpret_cast<raiden::AygitDurumu*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 19;
    if (ekran && (raiden::aygit_oku(raiden::AYGIT_IMLEC, &a) != 0 || raiden::aygit_oku(raiden::AYGIT_FARE, &a) != 0)) return 20;
    raiden::KartDurumu kd{};
    if (raiden::kart_durum(reinterpret_cast<raiden::KartDurumu*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 21;
    if (raiden::kart_durum(&kd) != 0 || kd.acik || kd.halkada >= 4096) return 22;
    if (!denetim && raiden::denetim_oku(liste, sizeof liste) != raiden::HATA_IZIN) return 23;
    if (denetim && raiden::denetim_oku(liste, sizeof liste - 1) != raiden::HATA_DEGER) return 24;
    if (denetim && raiden::denetim_oku(reinterpret_cast<char*>(0xFFFFFFFF80000000), sizeof liste) != raiden::HATA_ADRES) return 25;
    if (denetim) {
        const char bas[] = "denetim kaydi: ";
        const long r = raiden::denetim_oku(liste, sizeof liste);
        if (r < static_cast<long>(sizeof bas) || liste[r - 1] != '\n') return 26;
        for (uint64_t i = 0; i + 1 < sizeof bas; i++)
            if (liste[i] != bas[i]) return 26;
    }
    raiden::AgDurumu ad{};
    if (!ag && raiden::ag_durum(&ad) != raiden::HATA_IZIN) return 27;
    if (ag && raiden::ag_durum(reinterpret_cast<raiden::AgDurumu*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 28;
    if (ag && (raiden::ag_durum(&ad) != 0 || ad.arp_adet > raiden::ARP_AZAMI || (!ad.kart && (ad.ip || ad.arp_adet || ad.alinan)))) return 29;
    if (ag && ad.kart && !(ad.mac[0] | ad.mac[1] | ad.mac[2] | ad.mac[3] | ad.mac[4] | ad.mac[5])) return 29;
    for (unsigned long i = 0; ag && i < ad.arp_adet && i < raiden::ARP_AZAMI; i++)
        if (!ad.arp_ip[i]) return 29;
    raiden::PingCevabi pc{};
    if (!ag && raiden::ping(0x0A000202, 1, 1000, &pc) != raiden::HATA_IZIN) return 30;
    if (ag && (raiden::ping(0x0A000202, 1, 0, &pc) != raiden::HATA_DEGER || raiden::ping(0x0A000202, 1, raiden::PING_AZAMI_MS + 1, &pc) != raiden::HATA_DEGER ||
               raiden::ping(0x100000000ul, 1, 1000, &pc) != raiden::HATA_DEGER || raiden::ping(0x0A000202, 0x10000, 1000, &pc) != raiden::HATA_DEGER)) return 31;
    if (ag && raiden::ping(0x0A000202, 1, 1000, reinterpret_cast<raiden::PingCevabi*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 32;
    if (ag && !ad.kart && raiden::ping(0x0A000202, 1, 1000, &pc) != raiden::HATA_AG_YOK) return 33;
    raiden::PencereBilgisi pb[raiden::PENCERE_LISTE_AZAMI];
    if (!ekran && (raiden::pencere_liste(pb, 1) != raiden::HATA_IZIN || raiden::pencere_yonet(raiden::YONET_KAPAT, 0) != raiden::HATA_IZIN)) return 34;
    if (ekran && (raiden::pencere_liste(pb, 0) != raiden::HATA_DEGER || raiden::pencere_liste(pb, raiden::PENCERE_LISTE_AZAMI + 1) != raiden::HATA_DEGER ||
                  raiden::pencere_liste(reinterpret_cast<raiden::PencereBilgisi*>(0xFFFFFFFF80000000), 1) != raiden::HATA_ADRES)) return 35;
    if (ekran && (raiden::pencere_yonet(raiden::YONET_BUYUT + 1, 1) != raiden::HATA_DEGER || raiden::pencere_yonet(raiden::YONET_ONE, 0x100000000ul) != raiden::HATA_DEGER ||
                  raiden::pencere_yonet(raiden::YONET_TASI, 1, raiden::PENCERE_KONUM_AZAMI + 1, 0) != raiden::HATA_DEGER ||
                  raiden::pencere_yonet(raiden::YONET_TASI, 1, 0, -static_cast<int64_t>(raiden::PENCERE_KONUM_AZAMI) - 1) != raiden::HATA_DEGER)) return 36;
    const long pl = ekran ? raiden::pencere_liste(pb, raiden::PENCERE_LISTE_AZAMI) : 0;
    const long py = ekran ? raiden::pencere_yonet(raiden::YONET_KAPAT, 0) : 0;
    if (ekran && (pl == raiden::HATA_AYGIT ? py != raiden::HATA_AYGIT : pl < 0 || py != raiden::HATA_YOK)) return 37;
    const bool oturum = yet & raiden::YET_OTURUM;
    if (raiden::root_birak() != (oturum ? raiden::HATA_YOK : raiden::HATA_IZIN)) return 38;
    const long rd = raiden::root_durum();
    if (raiden::root_gir(metin, 1) != raiden::HATA_IZIN || rd < 0 || rd > 3 || rd == raiden::ROOT_VARSAYILAN) return 39;
    static raiden::KabukSatiri ks;
    const raiden::BaslatIstegi bi{"merhaba", 7, nullptr, 0, 0, 0, 0};
    if (raiden::kabuk_satir(&ks) != raiden::HATA_IZIN || raiden::baslat(&bi) != raiden::HATA_IZIN) return 40;
    raiden::yaz(metin);
    return 0;
}
