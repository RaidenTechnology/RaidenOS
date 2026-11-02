/*
 * RaidenOS UEFI yükleyici — Faz 0b.
 *
 * Akış: ekranı ve bellek haritasını oku → \raiden\cekirdek.elf'i ESP'den
 * yükle → kendi sayfa tablolarını kur → ExitBootServices → çekirdeğe atla.
 *
 * Metinler ASCII: OVMF'nin konsol fontunda ğ/ş/ı glifleri yok, seri çıktıda
 * da bozulurlar. Açılış ekranı çizildikten sonra metin ekrana değil yalnızca
 * seri porta gider (RaidenTerminal ve testler aynı satırları görür); hata
 * olursa yine ekrana da yazılır.
 */
#include "efi.h"
#include "elf.h"
#include "bootinfo.h"
#include "hane.h"

#define DORT_GB 0x100000000ULL

static EFI_SYSTEM_TABLE  *ST;
static EFI_BOOT_SERVICES *BS;

/* Derleyici yapı kopyalarında bunları çağırabilir; freestanding ortamda
 * libc yok, kendimiz veriyoruz. */
void *memset(void *hedef, int deger, size_t n)
{
    UINT8 *p = hedef;
    while (n--) *p++ = (UINT8)deger;
    return hedef;
}

void *memcpy(void *hedef, const void *kaynak, size_t n)
{
    UINT8 *p = hedef;
    const UINT8 *q = kaynak;
    while (n--) *p++ = *q++;
    return hedef;
}

/* ---- Konsol ----------------------------------------------------------- */

/* Açılış ekranı ekrandayken 1: metin doğrudan COM1'e (firmware onu zaten
 * kurmuş), firmware konsolu ekrana dokunmaz. */
static BOOLEAN seri_konsol;

static void outb(UINT16 port, UINT8 v) { __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(port)); }
static UINT8 inb(UINT16 port)
{
    UINT8 v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static void seri_bayt(UINT8 b)
{
    for (int i = 0; i < 100000 && !(inb(0x3F8 + 5) & 0x20); i++) {}   /* LSR: verici boş */
    outb(0x3F8, b);
}

static void yaz(const CHAR16 *s)
{
    if (!seri_konsol) {
        ST->ConOut->OutputString(ST->ConOut, (CHAR16 *)s);
        return;
    }
    for (; *s; s++) seri_bayt(*s < 0x80 ? (UINT8)*s : '?');
}

static void renk(UINTN on_plan)
{
    if (!seri_konsol) {
        ST->ConOut->SetAttribute(ST->ConOut, EFI_TEXT_ATTR(on_plan, EFI_BLACK));
        return;
    }
    /* Firmware'in seri terminali gibi VT100: EFI renk sırası → ANSI kodu. */
    static const UINT8 ANSI[16] = {30, 34, 32, 36, 31, 35, 33, 37, 90, 94, 92, 96, 91, 95, 93, 97};
    UINT8 k = ANSI[on_plan & 0xF];
    seri_bayt(0x1B);
    seri_bayt('[');
    seri_bayt((UINT8)('0' + k / 10));
    seri_bayt((UINT8)('0' + k % 10));
    seri_bayt('m');
}

static void yaz_sayi(UINT64 n)
{
    CHAR16 tampon[21];
    int i = 20;
    tampon[i] = 0;
    do {
        tampon[--i] = (CHAR16)(u'0' + n % 10);
        n /= 10;
    } while (n);
    yaz(&tampon[i]);
}

static void yaz_hex(UINT64 n)
{
    static const CHAR16 hane[] = u"0123456789ABCDEF";
    CHAR16 tampon[19];
    tampon[0] = u'0';
    tampon[1] = u'x';
    for (int i = 0; i < 16; i++)
        tampon[2 + i] = hane[(n >> (60 - 4 * i)) & 0xF];
    tampon[18] = 0;
    yaz(tampon);
}

static __attribute__((noreturn)) void durdur(void)
{
    for (;;) __asm__ volatile("hlt");
}

static __attribute__((noreturn)) void hata(const CHAR16 *adim, EFI_STATUS durum)
{
    seri_konsol = 0;                    /* hata ekranda da görünsün */
    renk(EFI_YELLOW);
    yaz(u"\r\n[HATA] ");
    yaz(adim);
    yaz(u"  durum=");
    yaz_hex(durum);
    yaz(u"\r\n");
    durdur();
}

/* 4 GiB'ın altında, sıfırlanmış sayfalar. Yükleyicinin çekirdeğe bıraktığı her
 * şey (çekirdek imajı, sayfa tabloları, BootInfo) burada durur: çekirdeğe
 * kimlik eşlemeli verdiğimiz bölge 0–4 GiB. */
static UINT64 alt4g_ayir(UINTN sayfa)
{
    EFI_PHYSICAL_ADDRESS adres = DORT_GB - 1;
    EFI_STATUS s = BS->AllocatePages(AllocateMaxAddress, EfiLoaderData, sayfa, &adres);
    if (EFI_ERROR(s)) hata(u"AllocatePages", s);
    memset((void *)(UINTN)adres, 0, sayfa * EFI_PAGE_SIZE);
    return adres;
}

static BOOLEAN guid_esit(const EFI_GUID *a, const EFI_GUID *b)
{
    const UINT8 *x = (const UINT8 *)a, *y = (const UINT8 *)b;
    for (int i = 0; i < 16; i++)
        if (x[i] != y[i]) return 0;
    return 1;
}

/* ---- Bellek haritası -------------------------------------------------- */

/*
 * Bu bellek türü, firmware'den devraldıktan sonra çekirdeğin serbestçe
 * kullanabileceği RAM mi?
 *
 * Burası yalnızca açılış ekranındaki özet için. Asıl karar, firmware
 * gittikten SONRA çekirdekte verilir: kernel/bellek/fiziksel.cpp,
 * pmm::kullanilabilir_mi. Yükleyici anında BootServices belleği hâlâ
 * firmware'indir, o yüzden burada yalnızca boş bellek sayılır.
 */
static BOOLEAN kullanilabilir_mi(UINT32 tip)
{
    return tip == EfiConventionalMemory;
}

static void bellek_haritasi(void)
{
    UINTN boyut = 0, anahtar, tanim_boyutu;
    UINT32 surum;
    EFI_MEMORY_DESCRIPTOR *harita = NULL;

    EFI_STATUS s = BS->GetMemoryMap(&boyut, NULL, &anahtar, &tanim_boyutu, &surum);
    if (s != EFI_BUFFER_TOO_SMALL) hata(u"GetMemoryMap (boyut sorgusu)", s);

    /* AllocatePool'un kendisi haritaya yeni bir kayıt ekleyebilir: pay bırak. */
    boyut += 8 * tanim_boyutu;
    s = BS->AllocatePool(EfiLoaderData, boyut, (void **)&harita);
    if (EFI_ERROR(s)) hata(u"AllocatePool", s);

    s = BS->GetMemoryMap(&boyut, harita, &anahtar, &tanim_boyutu, &surum);
    if (EFI_ERROR(s)) hata(u"GetMemoryMap", s);

    UINTN adet = boyut / tanim_boyutu;
    UINT64 sayfa = 0, bolge = 0;
    for (UINTN i = 0; i < adet; i++) {
        /* sizeof(EFI_MEMORY_DESCRIPTOR) ile değil, firmware'in bildirdiği
         * tanim_boyutu ile ilerliyoruz. */
        EFI_MEMORY_DESCRIPTOR *d = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)harita + i * tanim_boyutu);
        if (kullanilabilir_mi(d->Type)) {
            sayfa += d->NumberOfPages;
            bolge++;
        }
    }

    renk(EFI_LIGHTGRAY);
    yaz(u"Bellek    : ");
    renk(EFI_WHITE);
    yaz_sayi(sayfa * EFI_PAGE_SIZE / (1024 * 1024));
    renk(EFI_LIGHTGRAY);
    yaz(u" MB kullanilabilir, ");
    yaz_sayi(bolge);
    yaz(u" bolge (toplam ");
    yaz_sayi(adet);
    yaz(u" kayit)\r\n");

    BS->FreePool(harita);
}

/* ---- Ekran ------------------------------------------------------------ */

static EFI_GRAPHICS_OUTPUT_PROTOCOL *ekran_bul(void)
{
    static EFI_GUID gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    EFI_STATUS s = BS->LocateProtocol(&gop_guid, NULL, (void **)&gop);
    if (EFI_ERROR(s)) hata(u"GOP bulunamadi", s);
    return gop;
}

/* ---- Açılış ekranı ---------------------------------------------------- */

/* Çekirdeğin gösterisiyle aynı dil: koyu zemin, üstte kızıldan turuncuya bir
 * şerit, ortada 0/1 hanelerinden bitişik "RaidenOS" (maske: logo.inc,
 * tools/logo-uret.py), altında yükleme adımlarıyla dolan bir hane çubuğu.
 * Logo hanelerden çözülerek belirir, üzerinden bir ışık geçer. Ölçüler
 * 1280x800 için; başka çözünürlükte oranla ölçeklenir (kernel/gosteri ile
 * aynı kural). Çekirdek ekranı devralana dek ekranda bu kalır. */

#define ILERLEME_ADIM 5                 /* efi_main'deki ilerleme() çağrıları */

#include "logo.inc"

static struct {
    UINT32 *fb;                         /* NULL: biçim desteklenmiyor, çizim yok */
    UINT32 g, y, satir, olcek;
    EFI_GRAPHICS_PIXEL_FORMAT bicim;
    UINT32 hg, hy;                      /* logo ve çubuk hücresi */
    UINT32 zemin;
    UINT32 logo_x, logo_y;
    UINT32 cubuk_x, cubuk_y, cubuk_n, dolu;
} acilis;

static UINT32 olcekli(UINT32 v) { return (v * acilis.olcek + 128) / 256; }

static UINT32 piksel(UINT8 r, UINT8 g, UINT8 b)
{
    /* Küçük-endian 32 bit sözcükte bayt 0 en düşük bayttır. BGR biçiminde
     * bayt 0 mavi, RGB biçiminde kırmızıdır. */
    if (acilis.bicim == PixelRedGreenBlueReserved8BitPerColor)
        return (UINT32)r | (UINT32)g << 8 | (UINT32)b << 16;
    return (UINT32)b | (UINT32)g << 8 | (UINT32)r << 16;
}

/* (x, y) sol üst köşeli hg x hy hücreye h hanesini çizer. */
static void hane_ciz(UINT32 x, UINT32 y, UINT32 hg, UINT32 hy, int h, UINT32 on, UINT32 zemin)
{
    if (x + hg > acilis.g || y + hy > acilis.y) return;
    for (UINT32 gy = 0; gy < hy; gy++) {
        UINT32 v = (2 * gy + 1) * 12 / (2 * hy);
        UINT8 bitler = v >= 1 && v <= HANE_Y ? HANE[h][v - 1] : 0;
        UINT32 *p = acilis.fb + (UINTN)(y + gy) * acilis.satir + x;
        for (UINT32 gx = 0; gx < hg; gx++) {
            UINT32 u = (2 * gx + 1) * 8 / (2 * hg);
            p[gx] = u >= 1 && u <= HANE_G && (bitler >> (HANE_G - u) & 1) ? on : zemin;
        }
    }
}

static UINT32 rastgele(void)            /* xorshift32 */
{
    static UINT32 t = 0x9E3779B9;
    t ^= t << 13;
    t ^= t >> 17;
    t ^= t << 5;
    return t;
}

/* Raiden yukarıdan aşağı koyulaşan kırmızı; OS'nin dışı gri, içi siyaha yakın. */
static UINT32 logo_rengi(char ch, UINT32 r)
{
    switch (ch) {
    case 'R': return piksel((UINT8)(255 - r * 6), (UINT8)(48 - r * 2), (UINT8)(44 - r));
    case '1': return piksel(168, 168, 178);
    case '2': return piksel(58, 58, 66);
    default:  return piksel(22, 22, 28);
    }
}

static void logo_hucresi(UINT32 c, UINT32 r, int h, UINT32 on)
{
    hane_ciz(acilis.logo_x + c * acilis.hg, acilis.logo_y + r * acilis.hy, acilis.hg, acilis.hy, h, on, acilis.zemin);
}

static void logo_yerine(UINT32 c, UINT32 r)
{
    const char ch = LOGO[r][c];
    logo_hucresi(c, r, (int)((c + r) & 1), ch == '.' ? acilis.zemin : logo_rengi(ch, r));
}

/* Çözülme: logo kutusunda seyrek 0/1 yağmuru; soldan sağa ilerleyen akkor bir
 * cephe harfleri açığa çıkarır, geride kalan sütunlar yerine oturur. ~1 sn. */
static void logo_coz(void)
{
    enum { CEPHE = 10, ADIM = 3 };
    const UINT32 yagmur = piksel(58, 10, 14), kor = piksel(110, 16, 20), akkor = piksel(255, 190, 160);
    for (UINT32 on = 0; on < LOGO_SUTUN + CEPHE + ADIM; on += ADIM) {
        for (UINT32 c = 0; c < LOGO_SUTUN; c++)
            for (UINT32 r = 0; r < LOGO_SATIR; r++) {
                if (c + CEPHE <= on) {          /* yerinde: bir kez çizilir */
                    if (c + CEPHE + ADIM > on) logo_yerine(c, r);
                    continue;
                }
                const UINT32 z = rastgele();
                const int h = (int)(z >> 8 & 1);
                if (c > on)                     logo_hucresi(c, r, h, z % 6 == 0 ? yagmur : acilis.zemin);
                else if (LOGO[r][c] != '.')     logo_hucresi(c, r, h, akkor);
                else                            logo_hucresi(c, r, h, z % 4 == 0 ? kor : acilis.zemin);
            }
        BS->Stall(18000);
    }
}

/* Çözülme bitince harflerin üzerinden soldan sağa bir ışık şeridi geçer. */
static void logo_parilti(void)
{
    enum { ENI = 6, ADIM = 3 };
    const UINT32 isik = piksel(255, 225, 210);
    for (UINT32 s = 0; s < LOGO_SUTUN + ENI + ADIM; s += ADIM) {
        for (UINT32 i = 0; i < ADIM && i < s; i++) {            /* arkasında kalanlar */
            const UINT32 c = s - i - 1;
            if (c >= ENI && c - ENI < LOGO_SUTUN)
                for (UINT32 r = 0; r < LOGO_SATIR; r++) logo_yerine(c - ENI, r);
        }
        for (UINT32 i = 0; i < ADIM; i++) {                     /* önüne eklenenler */
            const UINT32 c = s + i;
            if (c < LOGO_SUTUN)
                for (UINT32 r = 0; r < LOGO_SATIR; r++)
                    if (LOGO[r][c] != '.') logo_hucresi(c, r, (int)((c + r) & 1), isik);
        }
        BS->Stall(7000);
    }
}

static void acilis_ciz(EFI_GRAPHICS_OUTPUT_PROTOCOL *gop)
{
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *b = gop->Mode->Info;
    if (b->PixelFormat != PixelRedGreenBlueReserved8BitPerColor &&
        b->PixelFormat != PixelBlueGreenRedReserved8BitPerColor)
        return;
    acilis.fb = (UINT32 *)(UINTN)gop->Mode->FrameBufferBase;
    acilis.g = b->HorizontalResolution;
    acilis.y = b->VerticalResolution;
    acilis.satir = b->PixelsPerScanLine;
    acilis.bicim = b->PixelFormat;
    UINT32 og = acilis.g * 256 / 1280, oy = acilis.y * 256 / 800;
    acilis.olcek = og < oy ? og : oy;
    if (acilis.olcek < 128) acilis.olcek = 128;

    const UINT32 zemin = acilis.zemin = piksel(10, 10, 18);
    for (UINT32 y = 0; y < acilis.y; y++)
        for (UINT32 x = 0; x < acilis.g; x++) acilis.fb[(UINTN)y * acilis.satir + x] = zemin;
    for (UINT32 y = 0; y < olcekli(6); y++)
        for (UINT32 x = 0; x < acilis.g; x++) {
            UINT32 t = x * 255 / acilis.g;
            acilis.fb[(UINTN)y * acilis.satir + x] = piksel((UINT8)(90 + t * 165 / 255), (UINT8)(t * 110 / 255), 8);
        }

    acilis.hg = olcekli(8);
    acilis.hy = olcekli(12);
    const UINT32 bosluk = olcekli(36);
    const UINT32 genislik = LOGO_SUTUN * acilis.hg;
    const UINT32 yukseklik = LOGO_SATIR * acilis.hy + bosluk + acilis.hy;
    acilis.logo_x = acilis.g > genislik ? (acilis.g - genislik) / 2 : 0;
    acilis.logo_y = acilis.y > yukseklik ? (acilis.y - yukseklik) / 2 : 0;

    acilis.cubuk_n = LOGO_SUTUN;
    acilis.cubuk_x = acilis.logo_x;
    acilis.cubuk_y = acilis.logo_y + LOGO_SATIR * acilis.hy + bosluk;
    for (UINT32 i = 0; i < acilis.cubuk_n; i++)
        hane_ciz(acilis.cubuk_x + i * acilis.hg, acilis.cubuk_y, acilis.hg, acilis.hy, (int)(i & 1), piksel(58, 10, 14), zemin);

    logo_coz();
    logo_parilti();
}

/* Yükleme çubuğunu adım/ILERLEME_ADIM'a kadar doldurur; hücre hücre, kısa
 * aralarla (yükleme bir saniyeden kısa sürer, çubuk göz kırpmasın). */
static void ilerleme(UINT32 adim)
{
    if (!acilis.fb) return;
    const UINT32 hedef = acilis.cubuk_n * adim / ILERLEME_ADIM;
    const UINT32 zemin = piksel(10, 10, 18);
    for (; acilis.dolu < hedef; acilis.dolu++) {
        const UINT32 i = acilis.dolu;
        hane_ciz(acilis.cubuk_x + i * acilis.hg, acilis.cubuk_y, acilis.hg, acilis.hy, (int)(i & 1), piksel(230, 30, 42), zemin);
        if (i + 1 < acilis.cubuk_n)     /* ilerleyen uç akkor */
            hane_ciz(acilis.cubuk_x + (i + 1) * acilis.hg, acilis.cubuk_y, acilis.hg, acilis.hy, (int)((i + 1) & 1), piksel(255, 190, 160), zemin);
        BS->Stall(4000);
    }
}

/* ---- Dosya ------------------------------------------------------------ */

/* Yükleyicinin okunduğu diskten (ESP) bir dosyayı belleğe alır. Dosya yoksa
 * zorunlu değilse NULL döner, zorunluysa durur. */
static void *dosya_oku(EFI_HANDLE imaj, const CHAR16 *yol, UINT64 *boyut, BOOLEAN zorunlu)
{
    static EFI_GUID imaj_guid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
    static EFI_GUID dosya_sistemi_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
    EFI_LOADED_IMAGE_PROTOCOL *yuklenen;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *dosya_sistemi;
    EFI_FILE_PROTOCOL *kok, *dosya;

    EFI_STATUS s = BS->HandleProtocol(imaj, &imaj_guid, (void **)&yuklenen);
    if (EFI_ERROR(s)) hata(u"LoadedImage", s);
    s = BS->HandleProtocol(yuklenen->DeviceHandle, &dosya_sistemi_guid, (void **)&dosya_sistemi);
    if (EFI_ERROR(s)) hata(u"SimpleFileSystem", s);
    s = dosya_sistemi->OpenVolume(dosya_sistemi, &kok);
    if (EFI_ERROR(s)) hata(u"OpenVolume", s);
    s = kok->Open(kok, &dosya, (CHAR16 *)yol, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(s) && !zorunlu) {
        kok->Close(kok);
        return NULL;
    }
    if (EFI_ERROR(s)) hata(u"Dosya acilamadi", s);

    /* Boyutu öğrenmenin en kısa yolu: sona git, konumu oku, başa dön. */
    dosya->SetPosition(dosya, ~0ULL);
    dosya->GetPosition(dosya, boyut);
    dosya->SetPosition(dosya, 0);

    void *tampon;
    s = BS->AllocatePool(EfiLoaderData, *boyut, &tampon);
    if (EFI_ERROR(s)) hata(u"AllocatePool (dosya)", s);
    UINTN okunan = *boyut;
    s = dosya->Read(dosya, &okunan, tampon);
    if (EFI_ERROR(s) || okunan != *boyut) hata(u"Dosya okunamadi", s);

    dosya->Close(dosya);
    kok->Close(kok);
    return tampon;
}

/* ---- Çözünürlük --------------------------------------------------------- */

/* "1290x726" gibi bir metni okur; olmazsa 0. */
static BOOLEAN olcu_coz(const char *m, UINT64 n, UINT32 *g, UINT32 *y)
{
    UINT32 d[2] = {0, 0};
    int i = 0;
    for (UINT64 k = 0; k < n; k++) {
        if (m[k] >= '0' && m[k] <= '9') {
            if (d[i] > 100000) return 0;
            d[i] = d[i] * 10 + (UINT32)(m[k] - '0');
        } else if (m[k] == 'x' && i == 0 && d[0]) {
            i = 1;
        } else {
            break;                      /* satır sonu ya da çöp */
        }
    }
    if (i != 1 || !d[0] || !d[1]) return 0;
    *g = d[0];
    *y = d[1];
    return 1;
}

/* \raiden\ekran.txt varsa ("GxY"; run.ps1 ana makinenin ekranından yazar)
 * bu kutuya sığan modlardan en-boy oranı kutununkine en yakın olanların en
 * büyüğünü seçer. Dosya yoksa (testler) firmware'in seçtiği mod kalır. */
static void cozunurluk_sec(EFI_HANDLE imaj, EFI_GRAPHICS_OUTPUT_PROTOCOL *gop)
{
    UINT64 n;
    char *metin = dosya_oku(imaj, u"\\raiden\\ekran.txt", &n, 0);
    if (!metin) return;
    UINT32 kg = 0, ky = 0;
    BOOLEAN gecerli = olcu_coz(metin, n, &kg, &ky);
    BS->FreePool(metin);
    if (!gecerli) return;

    UINT32 en_iyi = gop->Mode->Mode;
    UINT64 en_iyi_sapma = ~0ULL, en_iyi_alan = 0;
    for (UINT32 m = 0; m < gop->Mode->MaxMode; m++) {
        UINTN boyut;
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *b;
        if (EFI_ERROR(gop->QueryMode(gop, m, &boyut, &b))) continue;
        UINT32 g = b->HorizontalResolution, y = b->VerticalResolution;
        BOOLEAN uygun = (b->PixelFormat == PixelRedGreenBlueReserved8BitPerColor ||
                         b->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) &&
                        g <= kg && y <= ky;
        BS->FreePool(b);
        if (!uygun) continue;
        /* Oran farkı binde: |g/y - kg/ky| / (kg/ky). %2'ye kadarı aynı sayılır. */
        INT64 fark = (INT64)g * ky - (INT64)y * kg;
        UINT64 sapma = (UINT64)(fark < 0 ? -fark : fark) * 1000 / ((UINT64)y * kg);
        if (sapma <= 20) sapma = 0;
        UINT64 alan = (UINT64)g * y;
        if (sapma < en_iyi_sapma || (sapma == en_iyi_sapma && alan > en_iyi_alan)) {
            en_iyi = m;
            en_iyi_sapma = sapma;
            en_iyi_alan = alan;
        }
    }
    if (en_iyi != gop->Mode->Mode) gop->SetMode(gop, en_iyi);
}

/* ---- ELF -------------------------------------------------------------- */

typedef struct {
    UINT64 giris;       /* sanal */
    UINT64 sanal;       /* imajın sanal başlangıcı (sayfa hizalı) */
    UINT64 fiziksel;    /* imajın konduğu fiziksel adres */
    UINT64 boyut;       /* bayt, sayfa hizalı */
} CekirdekImaji;

/* PT_LOAD segmentlerini tek bir bitişik fiziksel bloğa, sanal düzenlerini
 * koruyarak yerleştirir. Sanal → fiziksel eşlemesi sonra sayfa tablolarında. */
static CekirdekImaji elf_yukle(const UINT8 *dosya, UINT64 dosya_boyutu)
{
    const Elf64_Ehdr *eh = (const Elf64_Ehdr *)dosya;
    if (dosya_boyutu < sizeof(Elf64_Ehdr) ||
        eh->e_ident[0] != 0x7F || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L' || eh->e_ident[3] != 'F')
        hata(u"Cekirdek ELF degil", 0);
    if (eh->e_ident[4] != ELF_SINIF_64 || eh->e_ident[5] != ELF_KUCUK_ENDIAN ||
        eh->e_type != ELF_TIP_EXEC || eh->e_machine != ELF_MAKINE_X86_64)
        hata(u"Cekirdek x86-64 ELF64 EXEC degil", 0);
    if (eh->e_phoff + (UINT64)eh->e_phnum * sizeof(Elf64_Phdr) > dosya_boyutu)
        hata(u"Program basliklari dosya disinda", 0);

    const Elf64_Phdr *ph = (const Elf64_Phdr *)(dosya + eh->e_phoff);
    UINT64 en_dusuk = ~0ULL, en_yuksek = 0;
    for (UINT16 i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        if (ph[i].p_offset + ph[i].p_filesz > dosya_boyutu) hata(u"Segment dosya disinda", i);
        if (ph[i].p_vaddr < en_dusuk) en_dusuk = ph[i].p_vaddr;
        if (ph[i].p_vaddr + ph[i].p_memsz > en_yuksek) en_yuksek = ph[i].p_vaddr + ph[i].p_memsz;
    }
    if (en_yuksek == 0) hata(u"Yuklenecek segment yok", 0);

    CekirdekImaji k;
    k.giris = eh->e_entry;
    k.sanal = en_dusuk & ~(UINT64)(EFI_PAGE_SIZE - 1);
    k.boyut = (en_yuksek - k.sanal + EFI_PAGE_SIZE - 1) & ~(UINT64)(EFI_PAGE_SIZE - 1);
    k.fiziksel = alt4g_ayir(k.boyut / EFI_PAGE_SIZE);   /* sıfırlı: .bss hazır */

    for (UINT16 i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        memcpy((void *)(UINTN)(k.fiziksel + (ph[i].p_vaddr - k.sanal)),
               dosya + ph[i].p_offset, ph[i].p_filesz);
    }
    return k;
}

/* ---- Sayfa tabloları -------------------------------------------------- */

#define SAYFA_VAR      0x001ULL
#define SAYFA_YAZILIR  0x002ULL
#define SAYFA_BUYUK    0x080ULL     /* PD seviyesinde: 2 MiB sayfa */
#define ADRES_MASKESI  0x000FFFFFFFFFF000ULL

static UINT64 *alt_tablo(UINT64 *tablo, UINTN indeks)
{
    if (!(tablo[indeks] & SAYFA_VAR))
        tablo[indeks] = alt4g_ayir(1) | SAYFA_VAR | SAYFA_YAZILIR;
    return (UINT64 *)(UINTN)(tablo[indeks] & ADRES_MASKESI);
}

static void esle_4k(UINT64 *pml4, UINT64 sanal, UINT64 fiziksel)
{
    UINT64 *pdpt = alt_tablo(pml4, (sanal >> 39) & 511);
    UINT64 *pd   = alt_tablo(pdpt, (sanal >> 30) & 511);
    UINT64 *pt   = alt_tablo(pd,   (sanal >> 21) & 511);
    pt[(sanal >> 12) & 511] = fiziksel | SAYFA_VAR | SAYFA_YAZILIR;
}

static void esle_2m(UINT64 *pml4, UINT64 sanal, UINT64 fiziksel)
{
    UINT64 *pdpt = alt_tablo(pml4, (sanal >> 39) & 511);
    UINT64 *pd   = alt_tablo(pdpt, (sanal >> 30) & 511);
    pd[(sanal >> 21) & 511] = fiziksel | SAYFA_VAR | SAYFA_YAZILIR | SAYFA_BUYUK;
}

/* [bas, son) aralığını 2 MiB'lık sayfalarla kimlik eşler; 4 GiB altı zaten eşli. */
static void ustte_kimlik_esle(UINT64 *pml4, UINT64 bas, UINT64 son)
{
    const UINT64 iki_mb = 0x200000;
    for (UINT64 a = bas & ~(iki_mb - 1); a < son; a += iki_mb)
        if (a >= DORT_GB) esle_2m(pml4, a, a);
}

/*
 * Çekirdeğe verdiğimiz adres alanı:
 *   0 – 4 GiB            → kimlik eşleme, 2 MiB sayfalarla (BootInfo, harita,
 *                           framebuffer ve CR3 değişirken yükleyicinin kendisi)
 *   yükleyici + yığını   → 4 GiB üstündeyse ayrıca kimlik eşleme: CR3
 *   framebuffer            değiştikten sonra çekirdeğe atlayana kadar
 *                           buradan çalışıyoruz. (OVMF, RAM 4 GiB'ı aşınca
 *                           yükleyiciyi gerçekten yukarı koyuyor.)
 *   CEKIRDEK_SANAL_TABAN → çekirdek imajı, 4 KiB sayfalarla
 * Çekirdek kendi tablolarını kurup (kernel/bellek/sanal.cpp) bunları bırakır.
 */
static UINT64 sayfa_tablolari_kur(const CekirdekImaji *k, const EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *ekran,
                                  const EFI_LOADED_IMAGE_PROTOCOL *yukleyici, UINT64 yigin)
{
    UINT64 *pml4 = (UINT64 *)(UINTN)alt4g_ayir(1);
    const UINT64 iki_mb = 0x200000;

    for (UINT64 a = 0; a < DORT_GB; a += iki_mb)
        esle_2m(pml4, a, a);

    UINT64 imaj = (UINT64)(UINTN)yukleyici->ImageBase;
    ustte_kimlik_esle(pml4, imaj, imaj + yukleyici->ImageSize);
    ustte_kimlik_esle(pml4, yigin - 0x100000, yigin + 0x10000);   /* çağrı zinciri aşağı büyür */
    ustte_kimlik_esle(pml4, ekran->FrameBufferBase, ekran->FrameBufferBase + ekran->FrameBufferSize);

    for (UINT64 ofs = 0; ofs < k->boyut; ofs += EFI_PAGE_SIZE)
        esle_4k(pml4, k->sanal + ofs, k->fiziksel + ofs);

    return (UINT64)(UINTN)pml4;
}

/* ---- Devir ------------------------------------------------------------ */

static UINT64 acpi_rsdp_bul(void)
{
    static EFI_GUID acpi20 = EFI_ACPI_20_TABLE_GUID;
    for (UINTN i = 0; i < ST->NumberOfTableEntries; i++)
        if (guid_esit(&ST->ConfigurationTable[i].VendorGuid, &acpi20))
            return (UINT64)(UINTN)ST->ConfigurationTable[i].VendorTable;
    return 0;
}

/* Çekirdek clang ile ELF olarak derlenir ve System V çağrı kuralını kullanır;
 * biz MS ABI'deyiz. Bu öznitelik olmadan BootInfo* rcx'e gider, çekirdek rdi'den okur. */
typedef __attribute__((sysv_abi, noreturn)) void (*CekirdekGirisi)(BootInfo *);

/*
 * ExitBootServices'tan sonra firmware yok: ekrana yazamayız, bellek ayıramayız.
 * O yüzden haritanın tamponu ÖNCEDEN ayrılır. GetMemoryMap ile ExitBootServices
 * arasında hiçbir şey çağrılmamalı; harita değişirse anahtar geçersiz olur ve
 * spesifikasyonun dediği gibi bir kez daha denenir.
 */
static __attribute__((noreturn)) void cekirdege_gec(EFI_HANDLE imaj, BootInfo *bi, UINT64 pml4, UINT64 giris)
{
    UINTN kapasite = 0, boyut = 0, anahtar, kayit_boyutu;
    UINT32 surum;
    BS->GetMemoryMap(&kapasite, NULL, &anahtar, &kayit_boyutu, &surum);
    kapasite += 16 * kayit_boyutu;
    UINTN sayfa = (kapasite + EFI_PAGE_SIZE - 1) / EFI_PAGE_SIZE;
    kapasite = sayfa * EFI_PAGE_SIZE;
    EFI_MEMORY_DESCRIPTOR *harita = (EFI_MEMORY_DESCRIPTOR *)(UINTN)alt4g_ayir(sayfa);

    EFI_STATUS s = EFI_SUCCESS;
    for (int deneme = 0; deneme < 2; deneme++) {
        boyut = kapasite;
        s = BS->GetMemoryMap(&boyut, harita, &anahtar, &kayit_boyutu, &surum);
        if (EFI_ERROR(s)) break;
        s = BS->ExitBootServices(imaj, anahtar);
        if (!EFI_ERROR(s)) break;
    }
    if (EFI_ERROR(s)) hata(u"ExitBootServices", s);

    /* Buradan sonra firmware'e tek bir çağrı bile yok. */
    bi->bellek_haritasi = (UINT64)(UINTN)harita;
    bi->harita_boyutu = boyut;
    bi->kayit_boyutu = kayit_boyutu;

    __asm__ volatile("cli");
    __asm__ volatile("mov %0, %%cr3" : : "r"(pml4) : "memory");
    ((CekirdekGirisi)(UINTN)giris)(bi);
}

/* ---- Giriş ------------------------------------------------------------ */

EFI_STATUS EFIAPI efi_main(EFI_HANDLE imaj, EFI_SYSTEM_TABLE *st)
{
    ST = st;
    BS = st->BootServices;

    /* Firmware 5 dakika sonra makineyi yeniden başlatır; bekleyeceğimiz için kapat. */
    BS->SetWatchdogTimer(0, 0, 0, NULL);

    /* Mod değişimi konsolu sıfırlar: her şeyden önce. */
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = ekran_bul();
    cozunurluk_sec(imaj, gop);
    ST->ConOut->ClearScreen(ST->ConOut);
    acilis_ciz(gop);
    seri_konsol = acilis.fb != NULL;

    renk(EFI_LIGHTCYAN);
    yaz(u"RaidenOS yukleyici  -  Faz 0b\r\n\r\n");

    renk(EFI_LIGHTGRAY);
    yaz(u"Firmware  : ");
    yaz(ST->FirmwareVendor);
    yaz(u"  (UEFI ");
    yaz_sayi(ST->Hdr.Revision >> 16);
    yaz(u".");
    yaz_sayi(ST->Hdr.Revision & 0xFFFF);
    yaz(u")\r\n");

    yaz(u"Ekran     : ");
    yaz_sayi(gop->Mode->Info->HorizontalResolution);
    yaz(u"x");
    yaz_sayi(gop->Mode->Info->VerticalResolution);
    yaz(u"  framebuffer ");
    yaz_hex(gop->Mode->FrameBufferBase);
    yaz(u"\r\n");

    bellek_haritasi();
    ilerleme(1);

    /* CR3 değişince de kodumuz ve yığınımız eşli kalmalı: nerede olduklarını
     * sayfa tablolarına bildiriyoruz. */
    static EFI_GUID imaj_guid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
    EFI_LOADED_IMAGE_PROTOCOL *yukleyici;
    EFI_STATUS s = BS->HandleProtocol(imaj, &imaj_guid, (void **)&yukleyici);
    if (EFI_ERROR(s)) hata(u"LoadedImage", s);
    UINT64 yigin = (UINT64)(UINTN)&yigin;

    UINT64 dosya_boyutu;
    const UINT8 *dosya = dosya_oku(imaj, u"\\raiden\\cekirdek.elf", &dosya_boyutu, 1);
    ilerleme(2);
    CekirdekImaji k = elf_yukle(dosya, dosya_boyutu);
    ilerleme(3);

    yaz(u"Cekirdek  : ");
    yaz_sayi(dosya_boyutu / 1024);
    yaz(u" KB, giris ");
    yaz_hex(k.giris);
    yaz(u"\r\n");

    UINT64 pml4 = sayfa_tablolari_kur(&k, gop->Mode, yukleyici, yigin);
    ilerleme(4);

    BootInfo *bi = (BootInfo *)(UINTN)alt4g_ayir(1);
    bi->imza = BOOTINFO_IMZA;
    bi->surum = BOOTINFO_SURUM;
    bi->ekran.taban = gop->Mode->FrameBufferBase;
    bi->ekran.boyut = gop->Mode->FrameBufferSize;
    bi->ekran.genislik = gop->Mode->Info->HorizontalResolution;
    bi->ekran.yukseklik = gop->Mode->Info->VerticalResolution;
    bi->ekran.satir_piksel = gop->Mode->Info->PixelsPerScanLine;
    bi->ekran.bicim = gop->Mode->Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor
                          ? PIKSEL_RGBX : PIKSEL_BGRX;
    bi->cekirdek_fiziksel = k.fiziksel;
    bi->cekirdek_sanal = k.sanal;
    bi->cekirdek_boyut = k.boyut;
    bi->acpi_rsdp = acpi_rsdp_bul();
    ilerleme(5);

    renk(EFI_YELLOW);
    yaz(u"\r\nCekirdege geciliyor...\r\n");
    cekirdege_gec(imaj, bi, pml4, k.giris);
}
