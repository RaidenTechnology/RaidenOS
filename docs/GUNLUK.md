# RaidenOS geliştirme günlüğü

> Çalışma adı. Sıfırdan yazılan, sanal makinede (QEMU) çalışan, ana dili
> RaidenScript olan bir işletim sistemi.

Windows ve Linux genel amaçlı sistemlerdir: bir elektronikçi seri porta,
bir güvenlikçi ham pakete, bir yazılımcı derleyiciye ulaşmak için önce
sistemin soyutlamalarıyla boğuşur. RaidenOS'ta bunlar **dilin birinci sınıf
parçası**dır:

```rai
port = uart.open(0, 115200)        # elektronik: seri port bir satır
for paket in net.raw("eth0"):      # siber güvenlik: ham paket akışı
    if paket.tcp.syn:
        print(f"SYN {paket.ip.src}")
```

> `uart` ve `net.raw` henüz yok; bu hedef görünüş. Bugün çalışan: `include sys`
> (saat, uyu, kimlik, yetenek, arg, yaz, çık), `include fs` (oku, yaz, ekle, sil,
> dizin, listele, onaltilik, boy) ve `include ag` (bağla, gönder, oku, kapat, tara).

## Katmanlar

```
┌────────────────────────────────────────────────────────┐
│  Uygulamalar (.rai)  osilaskop · port tarayıcı · IDE   │  Faz 4
├────────────────────────────────────────────────────────┤
│  Sistem araçları (.rai)  ls · cat · hexdump · rm       │  Faz 3
├────────────────────────────────────────────────────────┤
│  RaidenScript VM  ← halka 3'te süreç, host köprüsüyle  │  Faz 2
│  sys.* · fs.* · ag.*  (hedef: uart · net.raw · kripto) │
├──────────── syscall + yetenek izinleri ────────────────┤
│  Çekirdek  bellek · kesmeler · zamanlayıcı · sürücüler  │  Faz 1
├────────────────────────────────────────────────────────┤
│  Önyükleme  kendi UEFI yükleyicimiz                     │  Faz 0
└────────────────────────────────────────────────────────┘
                QEMU sanal makinesi (kurulum yok)
```

## Hangi dil nerede

Her dil en güçlü olduğu yerde kullanılır; hepsi C ABI üzerinden tek imajda
birleşir.

| Dil | Alan | Neden orada |
|---|---|---|
| **Assembly** (x86-64) | CPU girişi, GDT/IDT yükleme, kesme girişleri, bağlam değiştirme, `syscall` girişi | Yazmaçlara ve özel komutlara (`lgdt`, `iretq`, `swapgs`) yalnızca o ulaşır |
| **C** (C17) | UEFI yükleyici, çekirdeğin `mem*`/`str*` tabanı | UEFI spesifikasyonu bir C API'sidir; yükleyici çıplak ve öngörülebilir olmalı |
| **C++20** (freestanding) | Çekirdek çekirdeği: bellek yöneticisi, zamanlayıcı, sürücüler, VFS, RaidenScript host'u | RaidenScript yorumlayıcısı da C++20 ve halka 3'te kendi `std` alt kümemizle çalışır. İstisna yalnızca kullanıcı tarafında; çekirdekte yok |
| **Rust** (`no_std`) | Güvenilmeyen girdiyi ayrıştıran her şey: ağ yığını, dosya sistemi imajı okuma, kriptografi | Dışarıdan gelen bayt dizisinin bellek hatasına dönüşmesini derleyici engeller |
| **RaidenScript** | Shell, araçlar, uygulamalar, sistem yapılandırması, protokol kütüphaneleri (Modbus, I2C sensörleri…) | Sistemin kullanıcıya bakan yüzü; dilin kendisi |
| **Python** (yalnızca host) | Disk imajı üretimi, QEMU'yu seri porttan süren test koşucusu | Geliştirme makinesinde çalışan araçlar; imaja girmez |

## Yol haritası

Her faz, **QEMU'da otomatik doğrulanabilen** bir kilometre taşıyla biter.

### Faz 0 — Önyükleme
- [x] Proje iskeleti, derleme ve çalıştırma betikleri
- [x] UEFI yükleyici: ekran, bellek haritası, framebuffer (`boot/`)
- [x] Pencere açmadan önyükleme testi (`tools/boot-testi.ps1`)
- [x] Yükleyici çekirdek ELF'ini ESP'den okur, segmentlerini yerleştirir
- [x] Sayfa tabloları: 0–4 GiB kimlik eşleme + çekirdek `0xFFFFFFFF80000000`'da
- [x] `ExitBootServices`, `BootInfo` yapısıyla çekirdeğe atlama
- [x] **Taşı:** çekirdek seri porta `RaidenOS cekirdegi ayakta` yazar ✔

### Faz 1 — Çekirdek
- [x] GDT, TSS (çift hata için ayrı IST yığını), IDT ve 32 istisna girişi
- [x] Çökme dökümü: yazmaçlar, #PF çözümü, yığın izi; host'ta `llvm-symbolizer`
      ile işlev + dosya:satır (`./tools/boot-testi.ps1 -Test sayfa|ud|bolme|cift|panik`)
- [x] Çökme dökümü ekrana da yazılır: seri çıktının geçmiş halkasından dökümün kendisi (başlıktan
      "Sistem durduruldu." satırına dek) kırmızı zeminde gösterilir; hepsi sığarsa yazı 2 kat, sığmazsa 1 kat.
      `panik` (2 kat), `derin` (16 satırlık iz, yüksekliğe sığmadığı için 1 kat) ve 800x600'lük `sayfakucuk`
      (genişliğe sığmadığı için 1 kat) senaryoları ekranı piksel düzeyinde denetler
- [x] Fiziksel bellek ayırıcı (bitmap): çift bırakma ve RAM dışı bırakma paniği,
      açılışta bütün belleği tarayan öz sınama (`-Test ciftbirak|ramdisi`)
- [x] `pmm::kullanilabilir_mi` politikası: BootServices belleği ayırıcıya verilir
      (+43 MB); öz sınama ACPI tablolarına ve RSDP'ye dokunulmadığını da denetler
- [x] ACPI_RECLAIM geri kazanımı: `acpi::kur` MADT'yi kendi yapısına kopyaladıktan sonra
      bu bölgeler ayırıcıya verilir (QEMU'da 72 KB); ardından boş sayaç bitmap ile
      karşılaştırılır, uyuşmazsa panik. Koruma öz sınaması geri kazanımdan önce koşar
- [x] Çekirdeğin kendi sayfa tabloları: doğrudan eşleme (HHDM, `0xFFFF8000…`),
      W^X (.text R-X, .rodata R--, .data RW-, NX + CR0.WP), framebuffer WC,
      eşlenmemiş null ve yığın koruma sayfası (`-Test null|yazkod|nx|yigin`)
- [x] 4 GiB üstü RAM ayırıcıda (`-Bellek 6G`); yükleyici de 4 GiB üstünden açılabiliyor
- [x] Çekirdek öbeği (heap): 16–2048 bayt boy sınıfları + sayfa tabanlı büyük
      nesneler, `new`/`delete` bağlı. Çift bırakma, use-after-free (zehir
      denetimi) ve büyük nesne taşması yakalanır (`-Test obekcift|obekuaf|obektasma`)
- [x] Buddy ayırıcı: 0-10 derece (4 KB - 4 MB) bloklar, `pmm::ayir(derece)`; sayfa başına bir
      durum baytı (RAM, boş blok başı, verilmiş blok başı, derece), boş listeler boş sayfaların
      içinde. Eş blok `s ^ (1 << k)` ile bulunur, bırakılınca yukarı doğru birleşir. 4 GiB altı
      ve üstü iki bölge, önce alt bölge verilir. Öz sınama her dereceden blok ayırır (hizalı,
      örtüşmesiz), sonra tüm RAM'i tek tek ayırıp bırakır ve listelerin ilk hâline döndüğünü
      denetler. Bloklar ilk kurulumda en düşük adres başta olacak şekilde dizilir. Öbeğin sanal adresleri de
      geri dönüyor: sıralı boş aralık tablosu, ilk uyan, komşularla birleşme, tepedeki aralık bırakılınca üst
      sınır iner
- [x] Yerel APIC + 1000 Hz periyodik tik; 8259 PIC kapalı. APIC sayacı ve TSC
      PIT'e karşı ölçülür, süre TSC'den (QEMU/TCG tik kaybediyor). Kesme
      içi çökmede yığın izi kesilen koda uzanır (`-Test kesmepanik|kesmeyok`)
- [x] ACPI: RSDP → XSDT/RSDT → MADT, sağlama toplamları denetlenir; işlemci
      listesi, I/O APIC'ler ve ISA yeniden eşlemeleri (QEMU'da IRQ0 → GSI 2)
- [x] I/O APIC: bütün girişler maskeli başlar; ISA IRQ n → vektör `0x40 + n`.
      ISO kutup/tetik bayrakları çözülür, ayrılmış değer paniktir. Öz sınama
      PIT'in tek atışını I/O APIC'ten alır, maskeliyken almadığını doğrular
- [x] PS/2 klavye (IRQ1 → vektör `0x41`): 8042 öz sınaması, sıfırlama (FA AA),
      set 1 çevirisi, Türkçe Q (KBDTUQ), Shift/Caps/AltGr, 0xE0 ve Pause dizileri.
      Kesme işleyicisi çözüp 256'lık halkaya koyar (açılışta önden yazılan tuşlar
      kaybolmasın); "satir" görevi Enter'da satırı
      seri porta UTF-8 + `U+` kodlarıyla yazar. Çözücü öz sınaması 12 dizi; `klavye`
      senaryosu QEMU monitöründen `sendkey` ile 30 tuş basar
- [x] Klavye: ölü tuşlar ¨ ´ ` ~ (AltGr+ğ/ş/,/ü) ve ^ (Shift+3): sonraki harfle
      birleşir (ë É à ñ, Türkçe â î û; ı ve İ de i sayılır), boşlukla ya da aynı
      tuşla kendisi, birleşmeyen harfle ikisi ayrı yazılır; geri silme ve Esc ölü
      tuşu iptal eder, Ctrl'li tuş onu düşürür. Caps/Num/Scroll Lock basılı
      tutulunca bir kez döner; LED'ler kesme içinde `ED` → ACK → maske → ACK
      durum makinesiyle gider (FE'de 3 kez yeniden, 100 ms yanıtsızsa yeniden
      başlar, onaylanan maske eskiyse yeniden gönderilir). Num Lock açılışta
      açık; kapalıyken tuş takımı ok/Home/End/PgUp/PgDn/Ins/Sil olur. Kabukta
      `klavye` kilit durumunu, onaylanan LED'leri ve bekleyen ölü tuşu yazar.
      Öz sınama 15 ölü tuş dizisi + 15 kilit/LED durumu; `olutus` senaryosu
      QEMU'da tuşlara basar ve LED onayını `klavye` komutuyla doğrular
- [x] Yazı tipinde klavyenin yazabildiği her karakter: AltGr sütunu (£ € ₺ ½ æ Æ ß)
      ve ölü tuşlarla yazılan 46 aksanlı harf, `yazi-uret.py` içinde taban
      harf + işaret satırlarından türetilir (büyük harfte iki satırlık işaret
      için gövde bir satır kısaltılır); üreteç aynı görünen iki glifi reddeder.
      Açılış öz sınaması klavye tablosundaki 209 karakterin hepsinin glifi
      olduğunu denetler, eksikse paniktir
- [x] Klavye tablosu KBDTUQ ile birebir: `tools/klavye-denetle.py` Windows'un
      `KBDTUQ.DLL`'ini salt okur (`KbdLayerDescriptor` → tarama kodu → VK →
      karakter tabloları, ölü tuş bileşimleri, Caps Lock öznitelikleri) ve
      `klavye.cpp`'deki tabloyla 339 hücre, 5 ölü tuş, 54 bileşim karşılaştırır.
      Bulunan 7 fark kapandı: AltGr+t = ₺, AltGr+ı = i, Shift+AltGr+ı = İ,
      Shift+AltGr+a = Æ, AltGr+" = <; Shift+AltGr sütunu ayrı (yoksa Windows
      gibi hiçbir şey yazmaz) ve Caps Lock yalnızca o sütunu olan tuşlarda
      AltGr'yi de büyütür. Bilerek farklı: Enter `\n`, Shift + tuş takımı rakam,
      ÿ Ÿ ý Ý fazladan bileşim, aynı ölü tuş iki kez ve ölü tuş + ölü tuş
      Linux gibi (Windows ikisini de yazar). Windows gibi Ctrl+Alt da AltGr'dir:
      tuşun AltGr karakteri varsa olay AltGr olarak gider (RaidenIDE Ctrl
      kısayolu sanmaz), yoksa Ctrl+Alt kısayolu kalır. Öz sınamada 12 AltGr dizisi
- [x] Seri port alımı (IRQ4 → vektör `0x44`): RaidenTerminal'e yazılan UTF-8
      çözülür (bozuksa U+FFFD), CR/LF tek Enter, DEL/BS geri silme, ok tuşu
      kaçış dizileri yutulur. Satır görevi klavyeyi ve seri terminali birlikte
      okur, yazılanı yansıtır (`raiden> ` istemi); `seri` senaryosu TCP soketinden
      bayt bayt yazar
- [x] İş parçacığı yığınları: 64 KiB'lık yuvaların tepesinde, altı eşlenmemiş
      koruma bölgesi; döngüsel yuva seçimi (bırakılmış yığına sarkan işaretçi
      sayfa hatası verir). Taşmada döküm hangi yığın olduğunu söyler, özyineleme
      tekrarları tek satıra iner (`-Test isyigini`)
- [x] Önleyici zamanlayıcı: çekirdek görevleri, 6 yazmaçlık bağlam değiştirme,
      sıra dönüşümlü 10 ms dilim (TSC ile ölçülür). pmm/öbek/vmm/yığın ve seri
      port önlemeye karşı korumalı (`cpu::KesmesizBolge`). Döküm çöken görevi
      söyler (`-Test gorevpanik`). Gösteri (`kernel/gosteri/`): hiç vazgeçmeyen
      iki görev, 0/1 hanelerinden kırmızı dama desenli iki çubuğu aynı anda,
      eşit hızda doldurur; yanlarında etiketler ve canlı sayılar (adım/s,
      geçiş/s, açık kalma süresi). Solda 0/1'lerden siyah bir karga (arkadan,
      başı sola dönük; maske `tools/karga-uret.py`); gözünden dümdüz yukarı
      kırmızı bir alev yükselir, ara sıra başını yavaşça sağa çevirir (kızıl
      bir cephe sütun sütun tarar, kenarlarda yavaşlar), gözünü kırpar,
      tüyleri kıpırdar, 3-9 saniyede bir kısa bir glitch geçirir (şeritler
      kayar, kenarlar kızıl/camgöbeği ayrışır). Hepsini üçüncü bir görev 0.75
      saniyede bir kare olarak çizer ve arada uyur (rüzgârsız, tamsayı DOOM ateşi). Düzen 1280x800
      için çizildi; başka çözünürlükte her ölçü (hücre, hane bit eşlemi dahil)
      oranla ölçeklenir
- [x] Açılış ekranı: yükleyici GOP'a bitişik "RaidenOS" logosunu (maske
      `tools/logo-uret.py`; Raiden kırmızı, OS'nin dışı gri, içi siyaha yakın)
      ve aşama aşama dolan bir ilerleme çubuğu çizer. Logo ~1 saniyede 0/1
      yağmurundan çözülür, üzerinden bir ışık geçer. O sırada metin çıktısı
      yalnızca seri porta gider (hata olursa ekrana da). 0/1 haneleri yükleyici
      ve çekirdekte ortak (`boot/hane.h`)
- [x] Ekranda terminal: seri çıktının aynası (`seri::ayna_kur`), sağ alt
      bölgede çerçeveli bir konsol. Açılışta son 8 KB'lık günlük baştan
      oynatılır; UTF-8 çözülür, Türkçe harfler 5x10'luk yazı tipiyle çizilir
      (`tools/yazi-uret.py` → `kernel/gosteri/yazi.inc`), imleç kalp atışıyla
      yanıp söner. Ekran darsa terminal açılmaz, karga ortalanır
- [x] Ekran oranı: `run.ps1` ana makinenin ekranını fiziksel pikselde ölçer
      ve pencereye sığan, ekranla aynı oranda bir kutu (ör. 1920x1080 ekranda
      1600x900) `raiden/ekran.txt`'ye yazar. Yükleyici bu kutuya sığan, oranı
      en yakın GOP modunu seçer. QEMU penceresi bu boyutta ortalanmış açılır,
      elle büyütülüp küçültülünce görüntü oranını koruyarak ölçeklenir
      (`tools/pencere.ps1`). Testler dosyasız, firmware'in 1280x800'ünde açılır
- [x] Uyku: `bekle_ms` görevi süre dolana kadar sıradan çıkarır; tik vakti
      geleni uyandırır, kimse hazır değilse işlemci `hlt`'te bekler. Uyanan
      görev çalışanı kesmez, sırasını bekler (meşgulken en çok bir dilim geç)
- [x] Çok çekirdek (SMP): uyanan görev, çalışanı kesmek yerine boştaki başka
      bir çekirdekte hemen çalışsın. Sırasıyla:
      1. [x] MADT'den işlemci listesi (I/O APIC ile aynı tablo), QEMU'da `-smp 4`
         (`run.ps1` ve testlerin varsayılanı; `boot-testi.ps1 -Cekirdek N`)
      2. [x] Uygulama işlemcilerini (AP) INIT–SIPI–SIPI ile uyandırma
         (`kernel/smp.cpp`): `kernel/arch/x86_64/trambolin.S` 1 MB altındaki
         boş bir sayfaya kopyalanır, AP'yi 16 → 32 → 64 bite çıkarır. Sayfalama
         açılırken komut düşük adreste olduğundan trambolinin kendi PML4'ü var
         (ilk 2 MB kimlik + çekirdeğin üst yarısı); çekirdeğe girince AP asıl
         köke geçer, BSP'nin CR0/CR4/EFER/PAT'ını, GDT ve IDT'sini yükler,
         yerel APIC'ini açar ve `hlt`'te park eder (iş almaz). Öz sınama her
         AP'nin kendi okuduğu APIC kimliğini ve yazmaçlarını BSP'ninkilerle
         karşılaştırır; CR4/PAT/EFER kopyası silinince yakalandığı denendi.
         Senaryolar: `normal` (4), `smp1` (tek çekirdek), `smpfazla` (10,
         `-cpu max`: 7 AP uyanır, 2'si sınır dışında uyarıyla kalır)
      3. [x] Çekirdek başına veri (`kernel/arch/x86_64/yerel.hpp`): her çekirdeğin
         bloğu (`simdiki`, GDT, TSS, çift hata yığını, syscall geçici alanı,
         kendi tik sayacı) `gs` tabanında. Halka 3 sınırında `swapgs`: syscall,
         halka 3'ten gelen kesme ve ilk iniş; sürecin GS tabanı hep 0
         (FSGSBASE kapalı), görev değişiminde saklanacak bir şey yok. AP'ler
         kendi APIC zamanlayıcısıyla tik sayar; ortak tik sayacı ve
         rastgelelik yalnızca BSP'de (görev halkası 5b'de her çekirdekte). Öz sınama: AP'nin GS'i
         kendi bloğu, kendi TSS'i yüklü, tiki ilerliyor. `gs_oku` süreci gs'ye
         kendi seçicisini yükleyip syscall ve kesmelerden sonra `gs:0x10`
         okur: hata adresi 0x10 olmalı (çekirdek bloğu sızmamalı). Çökme
         dökümü GS bozuksa önce onarır (`yerel::onar`, `gsbozuk` testi);
         eskiden kendi içinde sonsuza dek yeniden başlıyordu
      4. [x] Döndürmeli kilit (`kernel/arch/x86_64/kilit.hpp`): `KilitliBolge`
         önce kesmeleri kapatır, sonra döner. pmm, öbek, vmm, yığın ve seri
         donanım yolu kilitli (sıra: öbek/yığın → vmm → pmm). Sına-sına-kur;
         bilet kilidi QEMU'nun sırayla dönen çekirdeklerinde 4 çekirdekte
         12,8 s, 8'de 55 s sürüyordu (sıradaki çalışmıyorsa kilit boşta
         bekler). Aynı çekirdek aynı kilidi ikinci kez isterse panik
         (`kilitiki` testi); döküm sürerken döken çekirdekte kilitler sınırlı
         bekleyip geçer, öbür çekirdekler durur (aşağıda, 5b).
         Öz sınama bütün çekirdekleri bir engelde buluşturup aynı anda
         çalıştırır: kilitli oku-bekle-yaz sayacı kayıpsız, pmm aynı sayfayı
         iki çekirdeğe vermiyor (imza), boş sayfa sayısı geri dönüyor.
         Kilitsiz sayaç (5000/20000), kilitsiz pmm ve atomik olmayan kilit
         sınamada yakalandı. Engelsiz ilk sürüm kilitsiz hâli de geçiriyordu:
         AP'ler işi kendi tiklerinde görüyor, döngüler çakışmıyordu.
         Görev halkası adım 5b'de kilitlendi (aşağıda)
      5. [x] Görevleri çekirdeklere dağıtma, boştaki çekirdeği IPI ile dürtme;
         sayfa tablosu değişince TLB vurusu (shootdown)
         - [x] TLB vurusu (`kernel/arch/x86_64/tlb.cpp`): `vmm::kaldir` vmm
           kilidini bıraktıktan sonra öbür ayaktaki çekirdeklere posta kutusu
           + "kendim hariç herkes" IPI'si (0xF0) yollar, hepsi silene dek
           bekler; 1 s'de yanıt yoksa yanıtlamayanı söyleyip panik. Kilidi
           kesmesi kapalı bekleyen çekirdek IPI alamaz: beklerken posta
           kutusuna bakar. Öz sınama: AP eşlemeyi önbelleğe alır, BSP adresi
           başka sayfaya taşır, AP yeni sayfayı görmeli (vuruşsuz sürümde eski
           sayfayı görüyordu: QEMU da tablo yazımını izlemiyor); BSP kilit
           tutarken vurur, kilidi bekleyen AP yanıtlamalı (kancasız sürüm
           kilitleniyordu). Süreç alanları henüz yalnızca BSP'de: CR3 yeter
         - [x] Görev halkası kilidi ve çekirdek başına çalıştırma, boştakini
           IPI ile dürtme (`kernel/gorev.cpp`): her çekirdeğin kendi halkası
           ve kilidi var; AP'nin açılış akışı o halkanın kök görevi ("bosta"),
           her çekirdeğin tiki kendi halkasını işler (uyandırma, önleme).
           Görev göç etmez: halkayı yalnızca kendi çekirdeği çalıştırdığından
           kilit `baglam_degistir`'den önce bırakılır (kesmeler kapalı kalır),
           geçişin öbür yanına taşınmaz. `olustur` yaratanın çekirdeğine koyar:
           sürücüler, kabuk ve süreçler BSP'de kalır, tek çekirdek varsayımları
           bozulmaz; başka çekirdek `olustur_cekirdekte` ile açıkça istenir.
           `durt` ve `yasiyor_mu` bütün halkalara bakar. Hlt'e girmeden önce
           `bosta` kilit altında açılır, görev koyan onu kilit altında okur ve
           IPI (0xF1) yollar: uyandırma kaçmaz. Kimlik halkaya girmeden alınır
           (girdikten sonra görev öbür çekirdekte bitip gömülebilir). Biten
           görevin yığınını kendi çekirdeği gömer; liste kilit altında alınır,
           yığınlar kilit dışında bırakılır (birak → TLB vuruşu öbürlerini
           bekler). Öz sınama: her AP'de görev kendi çekirdeğinde ve BSP
           uyurken ilerler; bir AP'de üç inatçı görev önlenir; AP'de uyku;
           AP'nin tiki maskeliyken yeni görevi ve `durt`'u yalnızca IPI
           başlatır/uyandırır; durmadan vazgeçen iki görevin halkasına BSP 200
           görev koyar, hepsi çalışır; yığınlar geri döner. Yakalandığı
           denenen mutantlar: ekleme IPI'si yok, `durt` IPI'si yok, AP tiki
           halkayı işlemiyor, `yasiyor_mu` yalnız kendi halkasında, AP ölüleri
           gömmüyor, kilitsiz ekleme (3/3, 200'de 4-7 görev kayıp), `bosta`
           kilit dışında (kayıp uyandırma).
           Çökme: dökümü tek çekirdek yazar (aynı anda çöken ikincisi durur),
           öbürlerine durdurma IPI'si (0xF2) gider; kesmesi kapalı olanlar
           kilit ve vuruş beklerken kendileri durur. Önceden AP'deki bir vuruş
           çökmüş BSP'yi bekleyip dökümün ortasına ikinci bir panik yazıyordu
      **Azami sınır:** `acpi::CEKIRDEK_AZAMI` = 8, sabit dizi boyu; MADT daha
      fazlasını bildirse de fazlası uyandırılmaz, yalnızca uyarı yazılır
- [x] PCI tarama (`kernel/surucu/pci.cpp`): bütün veri yolları, aygıt tablosu, BAR
      adres ve boyutları. Öz sınama tabloyu aygıtlardan yeniden okur, framebuffer
      adresini ekran aygıtının BAR'ında arar (`pci` senaryosu: köprü arkasında ağ kartı)
- [x] Ağ kartı (`kernel/surucu/virtio_ag.cpp`): virtio-net 1.0, ikişer 64 girdilik
      kuyruk, DMA, MSI-X kesmesi alım görevini dürter. Öz sınama geçide ARP sorar,
      cevabı bekler (`ag` senaryosu). `run.ps1` QEMU kullanıcı ağıyla açar
- [x] Ağ yığını (`kernel/ag/ag.cpp`): ARP, IPv4, ICMP; adres DHCP'den gelir.
      Bozuk çerçeve, istenmemiş ARP cevabı ve parça reddedilir; öz sınama kartsız,
      elle kurulmuş çerçevelerle. Kabuk (`kernel/kabuk.cpp`): `yardim`, `ag`, `ping`
- [x] TCP (`kernel/ag/tcp.cpp`): istemci, bekle-ve-gönder, yeniden gönderim, FIN ve
      RST; `calistir +ag baglan <ip> <port> [metin]` selamı okur (halka 3). Karşıdan
      gelen bayt terminale temizlenerek yazılır. Sırası tutmayan RST ve sıra dışı veri
      kabul edilmez
- [x] Port tarayıcı: `calistir +tara tara <ip> [bas-son]` yarı açık tarar (SYN;
      açık/kapalı/süzgeçli), 32 eş zamanlı yoklama, en çok 1024 port. Araç halka 3'te
      (`user/programlar/tara.cpp`), `oldur` ile durur; yalnızca yerel ağ sınırı
      çekirdekte. `tcp` senaryosu hostta bir dinleyici açar, tarayıcı onu bulur,
      `baglan` selamını okur
- [x] Paket paneli: terminalin altında canlı trafik. Sürücünün izleme noktası her
      çerçeveyi özetler (`kernel/ag/paket.cpp`: ARP, IPv4, ICMP, TCP, UDP; bozuk ve
      kısa çerçeveler güvenle reddedilir, öz sınama elle kurulmuş çerçevelerle),
      halkaya koyar; ayrı bir görev saniyede on kez çizer, ağ yolu ekranı beklemez
- [x] Kullanıcı modu: halka 3, `syscall`, süreç başına adres alanı ve çekirdek yığını
      (`kernel/surec/`). Süreç işaretçisi çekirdekte doğrudan okunmaz; sayfa tablosu
      yürünür, kopya HHDM'den. Öz sınama her kaçış yolunu gerçek bir süreçle dener:
      çekirdeği okuma, ayrıcalıklı komut, W^X, kötü işaretçi, kötü yığın. FPU/SSE
      durumu süreç başına ve hevesli (LazyFP'ye karşı); yeni süreç sıfır yazmaçla başlar
- [x] ELF yükleyici (`kernel/surec/elf.cpp`): dosya güvenilmez girdi; W+X, taşan adres,
      çekirdek adresi, dinamik bağlama reddedilir. Programlar C++ (`user/programlar/`),
      derlemede imaja gömülür; argümanlar yığından
- [x] Yetenek (capability) tabanlı izinler: yetkiyi başlatan verir (`calistir +ag`,
      `+tara`), süreç yükseltemez; bağlantılar sürece ait, süreç ölünce kapanır. Tarama
      hedefi yerel ağ sınırı çekirdekte
- **Taşı:** iki süreç aynı anda çalışır, biri çökerse diğeri etkilenmez ✓
  (`surec` senaryosu: `calistir`, `ps`, `oldur`); `bekle <ms> <ad>` o adla çalışan
  süreç kalmayana dek en çok `<ms>` bekler (`sina` senaryosu uzun koşuyu sabit uyku yerine böyle bekler)

### Faz 2 — RaidenScript VM halka 3'te
Plan VM'i çekirdeğe gömmekti; halka 3'e alındı. Yorumlayıcı istisna atan, ağaç yürüyen,
derin özyinelemeli bir C++ programı: çekirdekte bir taşma ya da hata tüm sistemi düşürürdü,
süreçte yalnızca `rs` ölür. `mem.*` de bu yüzden yok; ham bellek betiğe açılmıyor.

- [x] Süreç öbeği (`SYS_OBEK_BUYUT`, süreç başına sınır, çekirdeğe yedek pay)
- [x] İstisna: `.eh_frame_hdr` üzerinden kendi çözücümüz, LSDA okuyucu, RTTI (`user/cxx/`).
      Yerli g++ ile aynı sonuç; `istisna_sinama` her açılışta öz sınamada koşar
- [x] `user/std/`: `string`, `vector`, `unordered_map`, `variant`, `optional`, `shared_ptr`,
      `function`, `iostream`, `cmath`… Yorumlayıcının kullandığı kadarı. Sayı biçimleme ve
      `strtod` tam ondalık aritmetikle, `std_sinama` çıktısının özeti yerli libstdc++'tan
- [x] Yorumlayıcı ELF olarak (`user/rs/`): `src/` upstream'in değiştirilmemiş kopyası.
      `rs` senaryosu 20 betiğin çıktısını yerli derlemeyle bayt bayt karşılaştırır
- [x] Terminal sürece geçer: `rs` ön plana alınır, Ctrl+C keser, Ctrl+D girdiyi bitirir,
      arka plan süreci girdi okuyamaz. Çıktı süzgeci geçerli UTF-8'i geçirir, kaçış
      dizilerini ve bozuk baytları nokta yapar
- [x] Host köprüsü: `include sys`, `include ag`. İzni çekirdek denetler, red betiğin
      yakaladığı hata olur (`rs +ag betik.rai`, `rs +tara betik.rai`)
- [x] Varsayılan dil kabuktan doğrudan: komut olmayan ama dile benzeyen satır (`1 + 2`,
      `x = 5`, `print(x)`, `include sys`, `fn f():`) REPL'i açar ve ilk girdisi olur; `.cik`
      kabuğa döner. İzin başa yazılır: `+yaz include fs`. Düz sözcük (`lss`) kabukta kalır
- **Taşı:** `raiden> rs` ile REPL gelir, `print(1 + 2)` çalışır ✓ (`repl`, `dogrudan`).
  Plandan sapma: açılışta değil komutla, çünkü kabuk ve gösterim yerinde kalıyor

```
raiden> rs +tara
>>> include ag
>>> ag.tara("10.0.2.2", 18070, 18090)
"18081"
```

Bilinen sınırlar: köprü liste ve tamsayı taşımaz
(açık portlar virgüllü metin, sayılar `5.0`). Yakalanmayan host hatası satır 1'i gösterir.
`sin`/`cos` x87 ile, |x| ≥ 2³⁰ için indirgeme kaba. `sort` O(n²), `shared_ptr` atomik değil.
Girdi satırı 120 kod noktası, ekran konsolu yalnızca BMP. Betiklerdeki `return` istisnayla
döner, yavaş. `+ag` her adrese bağlanabilir; hedef sınırı yalnızca `+tara`'da var.

### Faz 3 — Araçlar
- [x] RAM disk: `/betik` ve `/bin` imajdan salt okunur, `/veri` yazılabilir (kapanınca gider).
      Okumak açık, yazmak `+yaz`; bir yazan ya da birçok okuyan; ölen sürecin kilidi bırakılır.
      Sınırlar: 16 MB dosya, 64 MB toplam, 256 düğüm, yol 255 bayt
- [x] `ls`, `cat`, `hexdump`, `mkdir`, `rm`, `yaz` RaidenScript'te (`user/rs/araclar/`). Kabuk
      bilmediği komutu `/bin/<ad>.rai`'de arar; izin başa yazılır: `+yaz rm /veri/a`
- [x] `duzenle`: satır düzenleyici (`user/rs/araclar/duzenle.rai`); betik sistemin içinde yazılır
      ve aynı oturumda çalışır: `+yaz duzenle /veri/a.rai`, sonra `rs /veri/a.rai`. Girdiyi
      `sys.satir()` okur. Tam ekran değil: çıktı süzgeci kaçış dizilerini geçirmiyor
- [x] `/prog/<ad>`: gömülü programlar RAM diskte de görünür (kopya yok); araçlar gerçek ikili
      dosyalarda çalışır
- [x] Kalıcı disk: virtio-blk üstüne FAT32, `/disk` olarak bağlanır (`kernel/surucu/virtio_disk.cpp`,
      `kernel/rust/fat32.rs`). Diskten gelen bayt güvenilmez girdi: ayrıştırıcı Rust, her küme
      numarası denetlenir, zincirlerde döngü bulunur, bozuk disk hata döndürür. Uzun ve Türkçe
      adlar. Yazma sırası veri → FAT zinciri → dizin girdisi: yazmalar kesilirse en kötü boşta
      küme kalır. Öz sınama her açılışta RAM'de 53 kesinti noktası ve 400 bozuk disk dener;
      `tools/fat32.ps1` ev sahibinde bağımsız biçimleyici ve fsck'tir.
      `./run.ps1` `build/disk.img`'i yoksa oluşturur (varsayılan 256 MiB); `-Disk 2G` diski yerinde büyütür
      (`Fat32-Buyut`: FAT genişler, veri bölgesi kayar, dosyalar korunur; `diskbuyut` senaryosu). Sınırlar: tek birim,
      tek sektör istekler, 4 GiB dosya, açık en çok 32 FAT dosyası, saat yok (tarih 1980),
      `..` ve yeniden adlandırma yok; boşaltma kapatmada, ölen sürecinki sonraki açmada
- [x] `ps` halka 3'te: `/prog/ps` süreç tablosunu `SYS_SUREC_OKU` (sıra, çıktı) ile tek tek okur; izin
      gerekmez, salt okunur (kimlik, ad, yetenek, durum, çıkış kodu, çökme adı). Kabuktaki `ps` onu geçici
      süreç olarak başlatıp en çok 3 s bekler: geçici süreç listede görünmez ve tablonun 17. yuvası
      yalnız ona ayrılır, böylece `ps` 16 kayıtlık geçmişten hiçbirini itmez ve 16 süreç çalışırken
      de başlar. Geçici süreç sıradan yuvaya hiç düşmez; ayrık yuva doluysa `ps: baslatilamadi`
      der (yanıt vermeyen `ps` öldürülüp bitmesi beklendiğinden pratikte olmaz)
- [x] `oldur` halka 3'te: `/prog/oldur <kimlik|ad>` adı `SYS_SUREC_OKU` ile çözer (tablo sırasında ilk
      çalışan), `SYS_OLDUR` ile öldürür, bitmesini en çok 1 s bekler. `SYS_OLDUR` yeni `+oldur` izni
      ister (kendi alt süreçlerini durdurmak için `SYS_CALISTIR_DURDUR` ve `sys.sina` zaten var);
      kendini öldürmek `HATA_DEGER`, geçici süreç (`ps`, `oldur`) görünmez olduğundan `HATA_YOK`.
      Kabuk onu `ps` gibi geçici süreç olarak `+oldur` ile başlatır; root gerekmez, eski davranış
      korunur. `+oldur` başka programa yalnız root verebilir. Sınır: öldürme denetim kaydına girmez
- [x] `saat` halka 3'te: `/prog/saat` RTC saniyesini izinsiz `SYS_TARIH` ile alır, takvimi ortak
      `takvim_coz` (`user/rt/raiden.hpp`) ile çözer; gezginin tarih sütunu da aynı çözücüyü kullanır.
      Kabuk `ps`, `oldur`, `saat`'i tek tabloyla (ad + verilen izin) geçici süreç olarak başlatır;
      taşınan her komut bu tabloya bir satır ekler
- [x] `programlar` ve `diller` halka 3'te: çekirdekteki sınama programı, gömülü ELF ve dil tabloları
      izinsiz, salt okunur `SYS_KATALOG_OKU` (tür, sıra, girdi) ile tek tek okunur; `/bin` araçları
      `SYS_DIZIN_OKU` ile. Dil bilgisinin katalog girdisine sığdığı derlemede denetlenir
- [x] `fare`, `klavye`, `imlec` halka 3'te: `SYS_AYGIT_OKU` (tür, durum) `+ekran` ister, çünkü üçü de
      kullanıcı girdisini gözler; kabuk bu izni yalnız bu araçlara verir. Fare olay kuyruğu artık
      kilitle okunur, iki çekirdekten aynı anda boşaltılsa da olay kaybolmaz ya da ikilenmez
- [x] `kart` halka 3'te: argümansız `/prog/kart` sayaçları izinsiz `SYS_KART_DURUM` ile okur (karta
      dokunmaz, sahibi olan süreci rahatsız etmez); `kart sor ...` kabuktan izinsiz başlar ve
      "izin yok" der, karta erişim yine `calistir +kart` ister
- [x] `denetim` halka 3'te: kabuk aracı yalnız root iken `+denetim` ile başlatır (root değilken
      reddi yine kabuk denetim kaydına yazar). `SYS_DENETIM_OKU` halkanın anlık kopyasını tek
      çağrıda biçimlenmiş metin olarak verir; listenin ortasında yeni kayıt gelse de satırlar kaymaz
- [x] `ag` halka 3'te: kabuk aracı `+ag` ile başlatır; `SYS_AG_DURUM` adres, DHCP kirası, ARP
      tablosu ve sayaçları ham yapı olarak verir, biçimi `/prog/ag` kurar. ARP tablosu artık
      kesmesiz anlık kopyayla okunur, liste yazılırken yeni girdi gelse de satırlar karışmaz
- [x] `ping` halka 3'te: `SYS_PING` tek yankı gönderir (`+ag`, en çok 5 s bekler), sırayı ve
      istatistiği `/prog/ping` tutar. Aynı anda tek ping yürür, ikincisi `mesgul` alır; süreç
      öldürülünce bekleme hemen kesilir. Kabuğun geçici araç tablosu araç başına süre taşır
      (ping 300 s, diğerleri 3 s)
- [x] `pencere` halka 3'te: kabuk aracı `+ekran` ile başlatır; `SYS_PENCERE_LISTE` pencereleri
      ham yapı olarak verir, `SYS_PENCERE_YONET` açar, kapatır, taşır, öne alır, küçültür,
      büyütür. Konum ±100000 dışı ve bilinmeyen işlem reddedilir, kalıcı pencere kapanmaz
- [x] `bekle` halka 3'te: `/prog/bekle <ms> [ad]` izinsiz; süre `SYS_UYU`, adla bekleme `SYS_SUREC_OKU`
      ile 10 ms aralıkla yoklanır. Kabuk aracı en çok 65 s bekler (60 s sınırı + pay); kabuk yine
      bekleme bitene dek satır almaz, senaryolardaki `bekle` kullanımı değişmedi
- [x] `cik` halka 3'te: `/prog/cik` root oturumunu `SYS_ROOT_BIRAK` ile kapatır. Çağrı yeni `+oturum`
      iznini ister; kabuk bu izni yalnız `cik`'e verir, başka programa ancak root verebilir. Root
      oturumu yokken `HATA_YOK`. Çıkış denetim kaydına artık kabuk yerine çağıran süreç olarak
      (`root-cikis surec N (cik)`) geçer. İzin reddi kaydının ad tamponu 64 bayta çıktı: bütün
      izinler istenince adlar artık sessizce kesilmiyor, kayıt `kesik` işaretleniyor
- [x] `root` halka 3'te: `/prog/root` `+oturum` ile ön planda gizli girdi kipinde başlar. Satır görevi
      gizli satırı yankılamadan, geçmişe yazmadan sürece verir; okunan halka baytları ve ara tamponlar
      silinir. Parola `SYS_ROOT_GIR` ile sınanır: yalnız ön plandaki, gizli kipteki ve `+oturum`
      izinli süreç çağırabilir, PBKDF2 ve ceza süreç çağrısında geçer (kabuk bu sürede satır almaz,
      yazılanlar sürece gider). `SYS_ROOT_DURUM` oturumu ve varsayılan parolayı bildirir. Ctrl-C
      süreci öldürür, Ctrl-D gizli kipte yok sayılır. Denetim kaydı artık `root-giris/root-yanlis
      surec N (root)` biçiminde. Bu iş sırasında iki çekirdek hatası düzeldi: ön plan kimliği süreç
      çalışmaya başladıktan sonra yazıldığı için ilk `satir_oku` nadiren `HATA_IZIN` alıyordu (artık
      kesmesiz bölgede yazılıyor); çekirdek yığın sayfaları sıfırlanmadan veriliyordu (önceki sahibin
      kalıntısı kalıyordu, TCG'de eski kod sayfasından gelen yığın her yazımda yavaş SMC yoluna düşüp
      PBKDF2'yi ~150 kat yavaşlatıyordu)
- [x] Kabuk yorumlayıcısı halka 3'te: `/prog/kabuk` (ps'te görünmez, öldürülemez, kendi yuvası
      var). Çekirdek satırı düzenleyip `SYS_KABUK_SATIR` ile verir, kabuk satırı bitirene dek
      bekler; program `SYS_BASLAT` ile açılır. İzin politikası çekirdekte kaldı: hangi araca
      root'suz hangi izin verilir (`ping` +ag, `cik` +oturum, ...) ve hangisi yalnız root'a açıktır
      (`denetim`, `airblade`, `scarletquartz`, `midas`) çekirdekteki tabloda; tablo yalnız
      `BASLAT_KOMUT` ile istenen yerleşik komutlara uygulanır, `calistir`/`rs` her izin için root
      ister. Ret kaydı artık kabuk sürecinin kimliğiyle düşer. `YET_KABUK` hiçbir sürece
      verilemez; gizli girdi yalnız ön plandaki `root`'a açılır
- [ ] Satır düzenleme, geçmiş ve Tab tamamlama hâlâ çekirdekte: halka 3'e taşınacak.
      Çalışma dizini yok, yollar mutlak; `..` bilerek desteklenmiyor
- [ ] Ağ yığınını Rust'a taşı (şimdilik C++: `kernel/ag/`); `netmon`, `net.raw`
- [x] Gerçek donanım köprüsü: `./run.ps1 -Kart COM3` karta bağlı portu konuğun COM2'si yapar. Çekirdek sürücüsü
      (`kernel/surucu/kart.cpp`) COM2'yi karalama yazmacıyla yoklar, IRQ3 ile 4 KB'lık halkaya alır (taşan sayılır),
      tek sahipli `SYS_KART_AC/YAZ/OKU/KAPAT` ile `+kart` izniyle açılır; süreç ölünce sahiplik düşer.
      `/prog/kart`: `sor` (satır yollar, ilk cevap satırını bekler), `yaz`, `dinle [ms [metin]]`, `-o` ile `sohbet`;
      kabukta `kart` sayaçları gösterir. `kart` senaryosu: `tools/sahte-kart.py` ESP32 gibi cevap verir
      (ping, bilgi, led, UTF-8 yankı, sessiz, 400 baytlık satır, 300 satırlık akış, sahipsizken 6000 baytlık sel → 1906 taşan)
- **Taşı:** VM içinden host'a bağlı bir karta komut gönderilir

### Faz 4 — Uygulamalar
- [x] Elektronik: mantık analizörü. `calistir +kart +ekran mantik [-n adet] [-k kanal] [-t <kanal>y|d] [-f hz] [komut]`:
      karttan gelen onaltılık örnekleri (`3F`, `0x3F`; satırda boşluk ya da virgülle birden çok) 1-8 kanal
      kare dalga olarak alt alta çizer. Tetik (`-t 5y` yükselen, `-t 5d` düşen kenar) gelene dek görüntü
      canlı akar; tetikten önceki 60 örnek korunur, 540 örnek sonra yakalama kendiliğinden biter ve kart
      bırakılır. Bozuk değer taşıyan satır bütünüyle atlanır. Özet her kanal için kenar sayısı, yüksek
      oranı, yükselen kenarlardan periyot ve `-f` verilirse Hz / kHz / MHz frekans yazar; tek yazımla
      gider, kabuk yankısıyla karışmaz. `mantik` senaryosu üç koşuyu (kenar üretmeyen tetik, satır
      ortasında biten `-n`, satır ortasında biten tetikli yakalama) bağımsız Python modelinin sonucuyla ve
      47 pikseli çizim modelinden hesaplanan renklerle denetler
- [x] Elektronik: seri çizici. `calistir +kart +ekran cizici [-n adet] [-y alt:ust] [komut]`: karttan gelen
      `ad:deger` / `ad=deger` / düz sayı satırlarını (boşluk, virgül, sekme, `;` ayırır) 4 kanala dek renkli
      çizer; son 600 örnek görünür, y aralığı kendiliğinden ya da `-y` ile sabit. Çözülemeyen ve 256 baytı
      aşan satırlar atlanır, sayılır. Boşluk dondurur, Esc kapatır; `-n` dolunca kart bırakılır, özet seri
      porta yazılır ve pencere açık kalır. `cizici` senaryosu sahte kartın 115200 baud hızındaki sinüs ve
      kare dalgasını çizdirir, pikselleri y formülünden hesaplanan yerlerde denetler
- [x] Elektronik: devre hesapları. `/bin/devre.rai` (RaidenScript): `ohm` (V, I, R, P'den ikisi),
      `bolucu` (isteğe bağlı yükle), `seri` / `paralel`, `rc` (tau, kesim frekansı), `led` (E12 üst
      değer, akım, direnç gücü ve sınıfı), `e12` / `e24` (alt, üst, en yakın, sapma). Değerler SI önekli
      (`4k7`, `100n`, `20mA`, `4R7`); sonuç 4 anlamlı basamak ve mühendislik önekiyle yazılır
- [x] Dosya inceleme: `sha256`, `strings` (Türkçe metni de bulur), `entropi`, `elf` (segmentler,
      yazılabilir + çalıştırılabilir uyarısı). Özet, entropi ve segmentler `guvenlik` senaryosunda
      `Get-FileHash`, `llvm-strings`, `llvm-readobj` ile karşılaştırılır
- [x] Ağ: `+tara tara <ip> [bas-son]` (servis adlarıyla; hedef yerel ağla sınırlı), `+ag baglan`,
      `+ag http` (düz HTTP; TLS için `calistir +ag https`, aşağıda). QEMU kullanıcı ağında tarama port başına ~100 ms
- [x] Paket inceleyici: `+yakala paket [adet] [x]`; ARP, ICMP, TCP, UDP çözülür, açık metin yükün
      başı görünür. Kart karışık kipte değil: yalnızca bu makinenin trafiği ve yayınlar. Tek
      sahip, 64 çerçevelik halka; dolunca atılan sayılır, bildirim kaybın olduğu yerde çıkar:
      `yakaladolu` iki yakalanan arasındaki sıra boşluğunu bildirilen sayıyla karşılaştırır.
      `yakala` senaryosu QEMU'nun `filter-dump` çıktısıyla bayt bayt karşılaştırır
- [x] `elf <yol> bolum|sembol`: bölüm ve sembol tabloları; gerçek ikililer `llvm-readobj` ile
      karşılaştırılır, bozuk tablolar aracı düşürmez, adlardaki denetim baytları terminale gitmez
- [x] UDP (`kernel/ag/udp.cpp`): her yuva tek uçla eşleşir, başka kaynaktan gelen sürece ulaşmaz.
      `+ag dns <ad> [sunucu] [port]`: A ve CNAME; kimliği ya da sorusu tutmayan cevap yok sayılır,
      sıkıştırma döngüsü aracı düşürmez. DNSSEC yok, kimlik 16 bit
- [x] Rastgele üreteç (`kernel/kripto/rastgele.cpp`): ChaCha20, her istekte anahtar yenilenir;
      tohum RDSEED ya da RDRAND, bozuk donanım çıktısı elenir. Donanım yoksa kaynak "zayıf" olarak
      bildirilir (`kripto.rastgele_kaynak()`). TCP ilk sırası, kaynak portlar ve DNS kimliği buradan
      gelir.
- [x] Seri çıktı yazım bütünü (`seri::YazimKilidi`): bir `yaz` çağrısı, başka sürecin ya da kabuk
      yankısının araya girmesiyle bölünmez. Kilidi bırakan bekleyene sıra verir: durmadan yazan süreç
      kabuğu susturamaz, `oldur` ve Ctrl+C çalışır (`karisim`, `geveze`). Çökme dökümü kilidi beklemez
      (`yazimpanik`). Kesme içinden yazan süreç hata bildirimi de beklemez, satır arasına düşebilir.
- [x] Satır sınırı 512 karakter, tek sabitte (`kabuk::SATIR_AZAMI`). Aşan satır kısaltılıp
      çalıştırılmaz, söylenir: kısalmış komut başka iş yapabilir. Biten ön plan sürecinden kalan yarım
      satır kabuğa geçer ve görünür, Ctrl+C atar (`uzunsatir`).
- [x] DHCP istemcisi (`kernel/ag/dhcp.cpp`): adres, maske, geçit ve DNS artık koda gömülü değil.
      Kira yarılanınca yenilenir, dolunca adres bırakılır ve yeniden aranır; `ag` kiranın durumunu,
      `ag.bilgi()` ayarı gösterir (`+ag`), `dns` varsayılan sunucusunu buradan alır. Tarama yerel
      ağla ve en fazla /16 ile sınırlı: geniş maske tarayıcının alanını büyütmez. `dhcpsahte`
      senaryosu ham çerçeve konuşan sahte sunucuya (`tools/sahte-lan.py`) karşı koşar: bozuk
      teklif ve onaylar, red, kayıp paket, yenilemede red, kira sonu. Sunucu kimlik doğrulamaz
      (DHCP'nin doğası): aynı ağdaki sahte sunucu geçerli görünen kira verebilir. Teklif edilen
      adresin ağda boş olduğu ARP ile sınanmaz; bu yüzden adres çakışması fark edilmez
- [x] Root oturumu (`kernel/yetki.cpp`): `root` parola sorar, istem `raiden# ` olur, `cik` kapatır.
      `+ag`, `+tara`, `+yaz`, `+yakala`, `+sina` yalnızca bu oturumda verilebilir; root süreçlere kendiliğinden
      izin vermez. Varsayılan parola `raiden`, herkesçe bilinir ve girişte uyarı verir; değiştirmek
      için `RAIDEN_ROOT_PAROLA` ayarlanıp derlenir. İmaja yalnızca tuzlu özet girer
      (PBKDF2-HMAC-SHA256, 100.000 yineleme; OWASP daha yükseğini önerir, tek çekirdekte ve QEMU'da
      girişi yavaşlatmamak için böyle). Parola yansımaz, yanlış deneme 1 s'den 30 s'ye artan ceza
      alır, ceza sırasında yazılanlar atılır (`root`, `rootozel`). Sınırlar: kalıcı disk olmadığı için
      parola sistem içinden değiştirilemez ve ceza sayacı açılışta sıfırlanır; oturum zaman aşımına
      uğramaz; okumak hâlâ herkese açık; diski ele geçiren çekirdeği değiştirebilir.
- [x] ScarletQuartz katman 1 (`user/rs/araclar/scarletquartz.rai`, logo `docs/scarletquartz/`):
      root kabuğunda `scarletquartz [yol]` (yol verilmezse sorar) dosyaları yalnızca okur ve 18
      kurala göre yer, sorun, neden, öneriyle rapor verir: gömülü özel anahtar, AKIA anahtarı ve
      parola; ELF'te W+X segment, çalıştırılabilir yığın, tutarsız segment boyu, giriş noktası,
      bozuk başlık, `gets`/`strcpy` adları; metinde terminal kaçışı ve görünmez yön karakteri
      (Trojan Source); `.rai` betiğinde girdinin yazma/silme yoluna gitmesi ve `http://`;
      yüksek entropi (paketlenmiş ELF dahil). Taranamayanı da söyler (çok büyük, çok derin,
      okunamayan). Gizli değeri ve dosya içeriğini terminale yazmaz; çıkış kodu bulguda 1.
      `scarlet` senaryosu `zayifyap.rai`'nin açık ve yakın benzer örneklerinde 39 kaydı birebir
      bekler, `/prog` temiz, `/bin`'de yüksek ve orta yok. Sınırlar: yalnız bilinen kalıplar,
      "bulgu yok" açık yok demek değildir; betik izleme tek adımlı ve 512 karakterlik ifadeyle
      sınırlı (yanlış alarm da kaçırma da olur); `gets` adı çağrı kanıtı değildir; metin 256 KiB,
      ikili 8 MiB, derinlik 32 ile sınırlı; root kapısı kullanım kuralıdır, okuma herkese açık
      olduğundan `rs /bin/scarletquartz.rai` aynı taramayı yapar. Yolun güvenli yazılması
      çekirdeğin denetim karakterli dosya adını reddetmesine dayanır (senaryo sınar)
- [x] Denetim kaydı (`kernel/denetim.cpp`): root girişi ve yanlış parola (kaynağıyla: seri,
      klavye; parola kayda girmez), root olmayan kabukta istenen izin (adları izin tablosundan,
      `+denetim` dahil hepsi: `istenen +sina+denetim`) ve root aracı, süreçlerin
      izinsiz çağrısı, izinsiz dosya işleminin yolu ve çöken süreç (istisna, RIP) kaydedilir.
      Root kabuğunda `denetim` eskiden yeniye listeler. 128 satırlık halka: dolunca en eski
      gider, kaç satırın gittiği yazılır; arka arkaya aynı olay tek satırda sayılır (`x50`),
      tek bir kaba kuvvet denemesi halkayı boşaltamaz. Yol düşmanca olabilir: terminale yalnız
      yazdırılabilir ASCII gider, 48 bayttan uzunu `...` ile kesilir. `denetim` senaryosu 36
      satırı birebir ve halka dönüşünü bekler. Sınırlar: yeniden açılışta silinir (kalıcı disk
      yok); çok sayıda farklı olay eski olayları halkadan atabilir; özet zinciri yok, kaydın
      değiştirilmediği kanıtlanamaz; çekirdek içi öz sınama süreçleri kaydedilmez
- [x] Sınama çağrısı (`SYS_SINA`, izin `+sina`, RaidenScript'te `sys.sina`): bir süreç yalnızca
      `/prog/<ad>` gömülü programı ya da var olan `.rai` betiğini hedef olarak koşturabilir.
      Hedef izinsizdir (kendisi de sınama yapamaz), terminale yazamaz ve terminalden okuyamaz:
      girdisini (en çok 4 KiB) çağıran verir, çıktısının son 256 baytı geri döner. En çok 7
      argüman, 1-10.000 ms süre; süre dolarsa hedef öldürülür, bekleyen öldürülürse hedef de ölür.
      Sonuç: bitti/çöktü/zaman aşımı/öldürüldü, çıkış kodu, istisna, RIP ve hata adresi. Yuva
      sonuç okunana dek tutulur. Denetim kaydına her sınama yoluyla girer (`x40`); hedefin
      çöküşü ve izinsiz çağrısı girmez, yoksa tek bir sınama oturumu halkayı süpürürdü. Yolda
      sıfır bayt reddedilir. `sina` senaryosu hata kodlarını, kısa tamponda bölünen satırı, 40
      arka arkaya sınamayı (tablo 16 yuva) ve iki yönde öldürmeyi sınar. Sınırlar: hedef çağıranla
      aynı çekirdeği paylaşır, zaman aşımı en az 1 ms adımlıdır; hedefin bellek ve dosya
      kullanımı ayrıca sınırlanmaz (okuma herkese açık)
- [x] ScarletQuartz katman 2 (fuzzing): root kabuğunda `+sina scarletquartz --sina <yol> [deneme]`
      katman 1 taramasının üstüne yoldaki `.rai` betiklerini ve `/prog` programlarını `SYS_SINA` ile
      izinsiz alt süreçte örnek girdilerle koşturur (varsayılan 60, en çok 1000 deneme, hedef
      başına 2 s). Önce boş girdi, sonra sözlüğün her sözcüğü tek başına (betiğin dize sabitleri,
      ELF'in dizgeleri: dalı seçen sözcük oradadır), sonra yeni sonuç veren girdinin büyütülmüşü
      (taşma), kalanı satır ekleme, değiştirme, uzatma, karakter bozma, silme, kesme ve argüman
      mutasyonları. Çöken ve kilitleyen girdi havuza girmez. Bulgular: SQ-F01 çökme (istisna,
      RIP, girdi), SQ-F02 kilitlenme, SQ-F03 yakalanmamış betik hatası; aynı imza bir kez.
      Girdi rapora yazdırılabilir ASCII ve 60 karakterle geçer. Tohum sabit: aynı imaj aynı raporu
      verir. `scarlet2` senaryosu bilerek açıklı `zayif_hedef`te yığın taşmasını (dönüş adresi
      girdinin baytları: `#GP RIP 0x757a753a6e757a75` = "uzun:uzu") ve kilitlenmeyi, `sinahedef.rai`'de
      kilitlenme ve betik hatasını birebir bekler. Üçüncü hedef `sina_kenar` dört sınır davranışını
      gözlemlenebilir kılar (mutasyon sınamasıyla doğrulandı: her biri bozulunca `scarlet2` düşer):
      önce boş girdinin denenmesi (kilit, deneme 1), görünmez baytın önizlemede `?` olması (rapora
      kaçış baytı sızmaz), sözlük 32 bayt ve girdi 1300 bayt sınırları. Sınırlar: kara kutu, kapsam ölçümü yok (sözlük
      ve büyütme bunu kısmen kapatır); en çok 8 hedef (kalanı SQ-K05), satır en çok 1300 bayt,
      girdi 4 KiB; çöken girdi küçültülmez; hedefin yalnız son 256 bayt çıktısı görülür; sinanan
      süreçler denetim kaydına tek tek değil oturum olarak girer; ağ, dosya yazma, izinli yollar
      sınanmaz (hedef izinsizdir)
- [x] Kalıcı denetim kaydı: `/disk/denetim.kayit`. Çekirdek görevi saniyede bir halkadaki olayları
      ekler; her satır `R1|sira|acilis|olay|...|ozet` biçiminde, `ozet = sha256(onceki_ozet + "|" + govde)`.
      Zincir açılışlar arasında sürer, son satır okunamazsa `zincir-kopuk` yazılıp yeniden başlar.
      Kısmi yazmada (disk doldu) yalnız inmeyen satırlar yeniden denenir; ezilen olaylar `kayip`,
      16 MiB sınırı `sinir` satırı olarak görünür. Kayda yazma ve silme hiçbir sürece açık değildir,
      okuma `+denetim` ister; kimlik yol metniyle değil dizin girdisiyle denetlenir, büyük-küçük harf
      ve takma ad işe yaramaz. Sınırlar: anahtarsız zincir (diske erişen biri baştan hesaplayabilir),
      satır sınırında sondan kırpma görünmez, çökmede son ~1 s kaybolur, disk dolu açılırsa kayıt
      o açılışta kapalı kalır
- [x] Midas (`user/rs/araclar/midas.rai`, logo `docs/midas/`): root kabuğunda `+denetim midas <yol>`
      kaydı salt okur, zinciri ve sırayı doğrular, yolla eşleşen izleri raporlar. Kurallar: MD-Z01..Z05
      kayıt bütünlüğü (kırık zincir, atlayan sıra, çözülemeyen satır, yeniden başlayan zincir, kayıp),
      MD-Y01..Y04 yola yönelik (reddedilen erişim, yinelenen deneme, sınama, kayda müdahale),
      MD-S01..S03 oturum ve süreç (yanlış parola, yanlış denemelerden sonra giriş, çökme),
      MD-A01..A03 AirBlade eşleme (bir oturumda aynı adresten 3 ya da daha çok yanlış kod, bu yanlış
      kodlardan sonra eşleme, kilitliyken deneme; oturum açılış ve süreç kimliğiyle ayrılır). Çıkış 0 temiz
      ya da yalnız bilgi, 1 bulgu, 2 kullanım hatası. Rapor "saldırı olmadı" demez: "bu kayıtlarda iz
      yok" der ve kapsamı yazar. `mid*` senaryoları gerçek kaydı, bozulmuş kaydı, dolu diski, kuyruk
      taşmasını ve zinciri elle kurulmuş kaydı sınar; karar dalları mutasyon sınamasıyla doğrulandı
- [x] Siber güvenlik: TLS 1.3 istemcisi (`user/rt/tls_istemci.hpp`, `calistir +ag https [-p <parmak izi>] [-a <ad>]
      <ip> <port> [yol]`). Sunucuyla ortak kayıt katmanı `user/rt/tls_uc.hpp`'de. `TLS_CHACHA20_POLY1305_SHA256`, X25519,
      ECDSA P-256 (`p256_dogrula`: eğri ve aralık denetimi, Shamir çarpımı); `-a` verilirse SNI ve `Host` bu addır.
      Kök sertifika deposu olmadığı için güven parmak iziyle kurulur: istemci sertifikanın SHA-256 izini yazar,
      `-p` (AirBlade biçimi `AB:CD:…` ya da düz onaltılık) verilmezse ya da tutmazsa `unknown_ca` ile kapatır, çıkış 4.
      İz tutsa da CertificateVerify imzası, Finished ve sertifikanın geçerlilik tarihleri (RTC'ye göre, `SYS_TARIH`)
      denetlenir. ServerHello'da HelloRetryRequest, yanlış oturum kimliği / paket / grup, eksik `supported_versions`,
      istenmemiş uzantı, sıfır ortak sır; mesaj sırası, anahtar değişimi sınırında artık bayt, P-256 olmayan anahtar
      uygun uyarıyla reddedilir. CertificateRequest'e boş sertifikayla, KeyUpdate isteğine kendi KeyUpdate'iyle cevap
      verir, oturum biletlerini yok sayar, close_notify'siz kesilmeyi ayrıca bildirir. X.509 ayrıştırıcısı
      (`user/rt/x509_ham.hpp`) yalnız anahtarı ve tarihleri çıkarır; zincir ve ad doğrulanmaz. `https` senaryosu:
      host'taki `tools/tls-sunucu.py` 24 bağlantıyı karşılar (4'ü OpenSSL: SNI, iz yok / yanlış, 60 KB gövde; 20'si
      ham sunucu: parçalı kayıtlar, dolgu, KeyUpdate, CertificateRequest, bozuk imza / Finished / ServerHello, RSA ve
      süresi dolmuş sertifika, kesilme, uyarı) ve istemcinin gönderdiği uyarıyı denetler. Kabuk satırı artık 16
      sözcüğe, süreç 16 argümana kadar alır
- [x] Yazılım: hata ayıklayıcı (sistem içi IDE RaidenIDE: düzenleme, ipuçları, Ctrl+R ile çalıştırma). RaidenIDE'de
      F9 imlecin satırına kesme noktası koyar / kaldırır (program dururken de), F5 başlatır ya da sürdürür, F10
      üstünden, F11 adım, Shift+F11 çık; durulan satır sarı zeminle vurgulanır, yerel ve küresel değişkenler ipucu
      çubuğunda görünür, `hd>` istemi ve `hd:` satırları çıktı paneline girmez. Çekirdek: `SYS_CALISTIR` bayrağı
      (`CALISTIR_HATA_AYIKLA`) çocuğu `rs -h` ile başlatır, `SYS_CALISTIR_YAZ` çocuğun girdisine yazar (4 KB halka,
      boy 0 girdiyi kapatır); beslenen çocuk satır gelene, girdi kapanana ya da öldürülene dek bekler.
      Kabuk tarafı: `rs -h [-k satir,satir] dosya.rai` ilk deyimde (ya da ilk kesme noktasında) durur;
      `a` adım, `u` üstünden, `c` çık, `d` devam, `k N` / `s N` kesme noktası koy / sil, `l` liste, `g [ad]`
      değişkenler (yereli gölgeleyen küresel gizlenir), `b` bitir (çıkış 9), boş satır son komutu yineler,
      Ctrl+D kesmesiz sürdürür. Aynı satırdaki iç deyimde ikinci kez durmaz, prelude ve işlev / sınıf
      bildirimleri adımlanmaz. Yorumlayıcıya tek bir adım kancası eklendi (`user/rs/UPSTREAM.md`).
      `raidenidehd` senaryosu tuşları ve pikselleri, `ekran_sinama` çağrının hata yollarını sınar
- [x] Varsayılan diller: tek dil tablosu (`kernel/surec/surec.cpp` `DILLER`) uzantıdan çalıştırıcıyı bulur;
      RaidenScript ilk sırada, ön kurulu (`rs` imaja gömülü), istemde doğrudan yazılır. `diller` komutu tabloyu,
      `programlar` önce RaidenScript araçlarını (`/bin`) gösterir. Süreç öz sınaması RaidenScript'in ilk dil olduğunu,
      çalıştırıcısı olan her dilin imajda bulunduğunu, bir uzantının iki dile ait olmadığını ve her dilin RaidenIDE'de
      açıldığını denetler; başka dil eklense de bu kural bozulamaz

### Faz 5 — Masaüstü
- [x] PS/2 fare sürücüsü (`kernel/surucu/fare.cpp`): 8042 ikinci port, IRQ12, tekerlek (IntelliMouse) algılama, 
      taşan paketi atma, hizası kayan akışı toparlama; olaylar 64 girişlik halkada, dolunca kayıp sayılır. `fare` komutu özetler.
- [x] Toplanma animasyonu (`kernel/gosteri/gosteri.cpp`): açılışta 0/1 haneleri ekran kenarlarından gelip karga, çubuk ve 
      çerçeveleri oluşturur; son kare statik çizimle aynı koddan çıkar ve piksel piksel karşılaştırılır (`fark 0`). Bellek yetmezse doğrudan çizilir.
- [x] Ekranda fare imleci: birleştiricinin en üst katmanıdır; ekran kenarlarında durur, `imlec` komutu konumu yazar.
      Ekran tamponu ayrılamazsa (doğrudan çizim) imleç de pencere de yoktur.
- [x] Tab ile tamamlama (`kernel/kabuk.cpp`): komut ve `/bin` araçları, `+izin` adları, `calistir`'dan sonra program adları,
      gerisinde dosya yolları (baştaki `/` eksikse eklenir, harf büyüklüğü düzeltilir). Tek aday tamamlanır; birden çok aday
      varsa Tab sırayla gezer. Parola kipinde ve çalışan sürecin girdisinde kapalıdır.
- [x] Pencere yöneticisi (`kernel/gosteri/pencere.cpp`): masaüstü bellekteki bir tampona çizilir; her pencerenin kendi tamponu vardır.
      Tek bir birleştirici görevi 32 piksellik kirli karoları masaüstü, pencereler ve imleç sırasıyla birleştirip ekrana basar.
      En çok 8 pencere; başlıktan sürüklenir, `x` kapatır, tıklanan öne gelir. `pencere [ac | kapat | tasi | one]` komutu;
      `pencere ac` canlı bir sistem penceresi açar (açık kalma süresi, boş bellek, çekirdek, geçiş/s).
- [x] Terminal bir pencere: açılış animasyonu bitince terminal, içeriği eski yerinde kalacak biçimde 1 numaralı
      pencereye taşınır ve eski çerçevesi silinir. Kalıcıdır: `x` imi yoktur, `pencere kapat 1` "kapatilamaz" der,
      başlığın küçült düğmesi dışındaki her yerinden sürüklenir.
- [x] Görev çubuğu: ekranın altında, pencerelerin üstünde ve imlecin altında ayrı bir katman. Her pencereye numara
      sırasıyla bir düğme düşer, odaktaki kırmızıdır, sığmayan çizilmez; düğmeye tıklamak pencereyi öne getirir, düğmeler
      arasına tıklamak alttaki pencereye geçmez. Sağ uçta açık kalma süresi (`ss:dd:sn`) saniyede bir yenilenir.
      Pencere başlıkları çubuğun altına giremez.
- [x] Süreçlere ekran erişimi (`+ekran`, yalnızca root verir): halka 3'teki program `pencere_ac`, `pencere_ciz`,
      `pencere_kapat` çağrılarıyla en çok 2 pencere açar ve gövdesine 0xRRGGBB piksel kopyalar; çizim gövdeye kırpılır.
      Pencere sahibine bağlıdır: başka sürecin ya da çekirdeğin penceresine çizilemez, kapatılamaz. Süreç bitince ya da
      öldürülünce pencereleri kapanır; kullanıcı `x` ile kapatırsa sonraki çizimler tanıtıcı hatası alır. Başlıktaki
      denetim karakterleri `?` olur. `pencere` listesi sahibi `surec N` diye gösterir.
- [x] Süreç pencerelerine girdi: `pencere_olay(t, &olay, ms)` en çok `ms` bekleyip sıradaki olayı verir. Gövdenin
      içerik alanına tık (`OLAY_TIK`; sol, sağ, orta düğme), imleç içerik üstündeyken tekerlek (`OLAY_TEKERLEK`,
      artı aşağı) ve pencere öndeyken klavye (`OLAY_TUS`: karakter, tuş kodu, değiştiriciler) sürece iletilir;
      koordinatlar içerik alanının sol üstüne göredir. Klavye öndeki pencereye gider: süreç penceresi öndeyse tuşlar
      kabuğa gitmez, terminale tıklayınca geri döner (seri girdi her zaman kabuğa gider). Pencere başına 16 olaylık
      halka; doluysa yeni olay atılır. Başlık, iç boşluk ve görev çubuğu olay üretmez; sağ tık pencereyi öne getirmez.
- [x] Pencere düğmeleri: başlığın sağında sırayla kapat (`x`, kalıcıda yok), büyüt (yalnızca boyutlanır pencerede)
      ve simge durumuna küçült (`_`, terminal dahil hepsinde). Küçültülen pencere çizilmez, tıklanmaz, tuş almaz ve
      sıranın altına iner; görev çubuğundaki düğmesi içi boş çizilir. Düğmeye tık gizliyi geri getirir, öndekini
      gizler, arkadakini öne alır; `pencere one N` de gizliyi gösterir. Büyütme: `pencere_ac(ad, boy | PENCERE_BOYUTLANIR,
      g, v)` ile açılan süreç penceresi ekranı (görev çubuğu hariç) kaplar, içi boş geri al simgesi alır, sürüklenmez;
      süreç yeni içerik boyutunu `OLAY_BOYUT` (x, y) olarak alır (kuyruk doluysa en eski olay atılır, boyut olayı
      kaybolmaz). İkinci tık eski yer ve boyuta döndürür. Büyük tampon kilit dışında ayrılır. Gezgin boyutlanır açılır
      ve tüm ekrana yeniden dizilir. Kabukta `pencere kucult N`, `pencere buyut N`; liste `boyutlanir`, `buyuk`,
      `gizli` imlerini gösterir. `dugmeler` senaryosu fareyle düğmeleri, görev çubuğunu ve büyük gezgini piksel düzeyinde sınar
- [x] TCP sunucu tarafı (`+dinle`, yalnızca root verir): `tcp_dinle`, `tcp_kabul`, `tcp_dinle_kapat`. Dinleyici
      başına en çok 2 bekleyen bağlantı; doluysa en eski yarım bağlantı atılır, kurulmuş ama alınmamış varsa yeni
      SYN sessizce düşer (SYN selinde tablo dolmaz). SYN-ACK 1 s, 2 s aralıkla yinelenir, sonra yarım bağlantı silinir.
      `+dinle` dışarıya bağlanma izni vermez (`+ag` ayrı). Süreç bitince dinleyicileri ve alınmamış bağlantıları
      kapanır. ARP: MAC bilinmeyen adrese giden paket beklemeden soru yollar, yalnızca sorulan adresin cevabı
      öğrenilir (`dinle` senaryosu: host QEMU `hostfwd` ile konuğa bağlanır, iki mesajlaşma gidip gelir)
- [x] TLS için kripto temeli (kullanıcı alanında, `user/rt` başlıkları): HMAC-SHA256, HKDF ve TLS 1.3
      `HKDF-Expand-Label`, ChaCha20-Poly1305 AEAD (RFC 8439; etiket sabit sürede karşılaştırılır, tutmazsa çıktıya
      yazılmaz), X25519 (RFC 7748; sıfır ortak sır reddedilir). `kripto_sinama`: RFC vektörleri ve bilgisayarda
      Python `cryptography` ile üretilmiş özet sınamaları (130 AEAD boyu, 1050 Poly1305 kenar durumu, 48 X25519 noktası)
- [x] P-256 ECDSA imza (`user/rt/p256_ham.hpp`): Montgomery çarpımı (sabitler derleme anında hesaplanır), tam
      toplama formülü ve sabit süreli merdivenle skaler çarpım, RFC 6979 belirlenimci nonce. `kripto_sinama`:
      RFC 6979 örnekleri, 12 kenar anahtar, 24 imza (özet n'e eşit ya da büyük dahil); geçersiz gizli anahtar reddedilir
- [x] TLS 1.3 sunucusu (kullanıcı alanında; `user/rt/tls_ham.hpp`, `user/rt/tls_sunucu.hpp`): yalnız
      `TLS_CHACHA20_POLY1305_SHA256`, X25519, ECDSA P-256 kendinden imzalı sertifika (çalışırken üretilir; CN ve SAN
      `airblade`). Anahtar takvimi RFC 8448 örneğiyle sınanır; kayıt katmanı dolguyu, 2^14+256 sınırını ve sıra sonunu
      bilir. El sıkışma ClientHello'yu denetler (yinelenen uzantı, sıkıştırma, eksik uzantı, artık bayt, sıfır ortak sır
      uygun uyarıyla reddedilir), uyumluluk CCS'si, KeyUpdate ve close_notify desteklenir; istemci Finished sabit sürede
      karşılaştırılır. Sertifika sabit olarak 2026-01-01 – 2036-12-31 arası geçerli yazılır;
      HelloRetryRequest yok (X25519 payı göndermeyen istemci reddedilir). `tls` senaryosu: host'taki
      `tools/tls-istemci.py` 14 kez bağlanır (10 bozuk ClientHello, `cryptography` ile yazılmış ham istemciyle yanlış
      Finished ve KeyUpdate, OpenSSL ile iki bağlantı; ikincisinde OpenSSL sertifikayı güven kaynağı olarak doğrular)
- [x] AirBlade panosu ve cihaz eşleme (`calistir +dinle airblade [adet]`, 8443/TLS): tarayıcıdan açılan eşleme
      sayfası, eşlenen cihaza pano (`/`), `/durum` (JSON), `/logo.svg`, `/stil.css`. HTTP ayrıştırıcısı
      (`user/rt/http_ham.hpp`) katıdır: çıplak LF/CR, `Transfer-Encoding`, yinelenen `Content-Length`/`Host`/
      `Origin`/`Cookie`, satır katlama, ASCII dışı değer 400/501; 4096 bayt ya da 32 alanı aşan başlık 431, 128+
      karakterlik yol 414, 1024 baytı aşan gövde 413; her cevapta CSP, `nosniff`, `no-store`, `X-Frame-Options`,
      `Connection: close` (sertifika kendinden imzalı olduğu için HSTS yok). Eşleme (`user/rt/esleme_ham.hpp`):
      RaidenOS ekranına 6 haneli kod yazılır (4 rastgele bayttan reddetmeli örneklemeyle), sabit sürede karşılaştırılır;
      her yanlış koda 1 s gecikme, aynı koda 3 yanlış denemede yeni kod, toplam 9 yanlışta eşleme yeniden başlatılana
      dek kilitlenir. Doğru kodda 32 baytlık belirteç `__Host-ab` çerezine (`Secure; HttpOnly; SameSite=Strict`)
      yazılır; tek cihaz eşlenir. `POST /esle` için `Origin`, bağlanılan `https://` + `Host` ile aynı olmalıdır.
      Sayfa sertifika parmak izini gösterir, tarayıcı uyarısında karşılaştırılabilir. `http` senaryosu: 111 birim
      durumu; `airblade` senaryosu: `tools/airblade-istemci.py` parmak izini ve kodu seri günlükten okuyup 42 denetim
      yapar (bozuk istekler, yavaş istemci 408, yabancı köken, kod yenileme, kilit, sahte çerez, parçalı gövde)
- [x] AirBlade dosya aktarımı (`calistir +dinle +yaz airblade`): eşlenmiş cihaz `/disk/airblade` klasöründeki
      dosyaları panoda görür ve indirir (`GET /indir/<ad>`, akışla, `Content-Disposition` ile UTF-8 ad); panodaki
      "Dosya gönder" düğmesi dosyayı ham gövdeyle `POST /yukle/<ad>`'a yollar, sunucu 4096 baytlık parçalarla diske
      akıtır (en çok 8 MiB). Her şey aynı TLS 1.3 bağlantısından geçer. Kurallar (`user/rt/aktarim_ham.hpp`): ad yüzde
      kodundan çözülür ve yalnızca geçerli UTF-8 (en çok 3 bayt), 53 bayta kadar, `/ \ : * ? " < > |` ve denetim
      karakteri içermeyen, nokta ya da boşlukla başlamayan/bitmeyen olabilir; `..`, `%2F`, `%00` 400 alır. Var olan
      dosyanın üzerine yazılmaz (409), `Origin` denetlenir, yarıda kesilen yükleme silinir, alt dizinler listelenmez.
      `+yaz` yoksa indirme çalışır, yükleme kapalıdır (403). `/dosyalar` JSON listesi verir. `aktarim` senaryosu: ev
      sahibi imaja `/airblade` dizinini hazırlar, istemci 25 denetim yapar (300000 baytlık parçalı yükleme, Türkçe ad,
      kötü adlar, 8 MiB sınırı, yarım yükleme, indirme), sonra ev sahibi imajı fsck'den geçirip yüklenen baytları
      karşılaştırır; `aktarimikinci` aynı diskle yeniden açılır, dosyalar yerinde, `+yaz` olmadan yükleme kapalı
- [x] Uygulama denetim kaydı ve AirBlade işlemleri: `+dinle` izinli süreç `denetim_ekle(metin, boy)` çağrısıyla
      kayda `uygulama` satırı ekler. Süreç kimliğini ve adını çekirdek yazar, uygulama yalnızca metni verir (en çok
      128 bayt, denetim karakteri yok; kayıtta 48 bayttan sonrası kesik işaretlenir). Süreç başına jeton kovası:
      16 olay, 250 ms'de bir dolar; aşan çağrı `HATA_MESGUL` alır ve tek `uygulama-sinir` satırında birleşir, böylece
      bir süreç halkayı doldurup çekirdeğin kendi olaylarını ezemez. AirBlade açılış/kapanış, eşleme, yanlış kod,
      kilit, eşlenmeden istek, TLS reddi, yükleme ve indirmeyi karşı adresle yazar (`10.0.2.2 yuklendi 300000
      veri.bin`). `denetimekle` senaryosu sınırları, kovayı (kesirli dolum dahil) ve disk satırını sınar; AirBlade
      senaryoları kayıt satırlarını birebir karşılaştırır
- [x] AirBlade cihaz bilgisi: eşlenmiş panodaki `pano.js` tarayıcının bildirdiklerini (tür, sistem, tarayıcı, dil,
      ekran, dokunma, çekirdek, bellek, pil, saat dilimi) `POST /cihaz` ile yollar; AirBlade bunları terminale,
      panodaki "Bu cihaz" bölümüne ve denetim kaydına (`cihaz telefon, Android 14, Chrome 131`) yazar. Bilgi
      cihazın kendi beyanıdır, doğrulanamaz; katı ayrıştırıcı (`cihaz_ham.hpp`) bilinmeyen ya da yinelenen alanı,
      alan başına izinli karakter dışını ve aralık dışı sayıyı tümüyle reddeder (`cihaz bilgisi bozuk`)
- [x] AirBlade özellik açma/kapama ve Android yardımcı uygulaması: `calistir -o +dinle airblade` AirBlade'i ön
      planda açar (`-o`: terminal girdisi programa gider; `satir_oku` artık isteğe bağlı zaman aşımı alır).
      Terminalde `ozellikler`, `fener|sessiz|rahatsiz ac|kapat`, `cik` (ya da Ctrl+D) yazılır. Tarayıcı telefonun
      ayarlarına erişemediği için bu iş `android/airblade-yardimci` uygulamasıyla yapılır: kullanıcı adresi girer,
      uygulama sunucu sertifikasının SHA-256 parmak izini gösterir (terminaldekiyle karşılaştırılır, sonra o
      bağlantı için sabitlenir), 6 haneli kodla eşlenir, cihaz bilgisini yollar ve 2 saniyede bir `POST /ozellik`
      ile durumunu bildirir (`fener=0&sessiz=1&rahatsiz=x`; `x` = cihazda yok ya da telefon sahibi izin vermedi).
      Cevap bekleyen isteği taşır (`{"sira":1,"ad":"fener","ac":true}`); uygulama uygular ve sonraki raporda
      `sira=1&sonuc=tamam|olmadi|reddetti` ile onaylar. Telefon sahibi her özellik için "RaidenOS değiştirebilsin"
      anahtarını ayrı açar; kapalı özelliğe gelen istek reddedilir. Sessiz zil ve Rahatsız Etmeyin, Android'in
      "Rahatsız Etmeyin erişimi" iznini ister; Wi-Fi/Bluetooth Android 10'dan beri sıradan uygulamalarca açılıp
      kapatılamadığı için listede yok. Kurallar `user/rt/ozellik_ham.hpp`'de: katı rapor ayrıştırıcı, tek bekleyen
      istek (yenisi eskisinin yerine geçer), eski sıranın onayı `ozellik eski onay` olarak yazılır, istek ve
      sonuçlar denetim kaydına düşer (`fener ac istendi`, `10.0.2.2 fener acildi`). Uygulama Gradle'sız derlenir:
      `tools/android-derle.ps1` (aapt2, javac, d8, zipalign, apksigner; önce protokol sınıflarının birim sınaması).
      `ozellik` senaryosu: Python istemcisi yardımcı uygulamanın yerine geçip terminalden yazılan istekleri karşılar;
      `yardimci` senaryosu aynı akışı uygulamanın kendi `Protokol`/`Baglanti` sınıflarıyla (masaüstü JDK, TLS 1.3)
      koşar, parmak izi sabitlemesini (yanlış izle el sıkışma reddedilir) de sınar
- [x] AirBlade yardımcı uygulaması arka planda: "Uygulama kapalıyken de dinle" anahtarı açıksa eşleme süresince
      ön plan hizmeti (`connectedDevice` türü, kalıcı bildirim, bildirimden "Bağlantıyı kes") ve kısmi uyanık kilit
      tutulur; uygulama ekrandayken 2, değilken 5 saniyede bir yoklanır. Eşleme bitince hizmet kendini durdurur,
      süreç ölürse yeniden başlamaz (belirteç yalnızca bellekte). Yoklama turu (`Yoklayici`) Android'den bağımsızdır:
      komut uygulanıp onay isteği ağda kaybolursa onay sonraki rapora biner, komut ikinci kez uygulanmaz
- [x] AirBlade penceresi: root terminalde `airblade` yazmak AirBlade'i `+dinle +ekran +yaz` izinleriyle pencereli
      başlatır (AirBlade zaten çalışıyorsa yenisini açmaz, penceresini öne alır; root değilse reddedilir ve denetime
      yazılır). Pencerede büyük eşleme kodu, sertifika parmak izi, yükleme durumu, bağlı cihaz, özellik durumları
      ve son dört olay görünür. Tuşlar: R yeni kod (eşlenmemiş ve kilitli değilken; denetime "kod elle yenilendi"),
      F/S/D fener, sessiz, rahatsız etme aç/kapat, Esc kapatır. Yazı çizimi `user/rt/tuval_ham.hpp` içinde gezginle
      ortaktır. `airbladepencere` senaryosu reddi, öne almayı, tuşları, denetim satırını ve pencere piksellerini sınar
- [ ] AirBlade yardımcı uygulaması: iOS sürümü
- [x] Dosya gezgini, ilk dilim: `calistir +ekran gezgin [dizin]` (varsayılan `/`). Önce dizinler, sonra dosyalar ad
      sırasıyla; dizinin başında `..`. Tık seçer, seçiliye ikinci tık açar (dizine girer; dosyayı önizler); tekerlek üçer satır kaydırır. Klavye: oklar, Page Up/Down, Home/End, Enter açar, Backspace üst dizine
      çıkar (geldiği dizini seçili bırakır), Esc kapatır. Üstte yol, altta seçilinin boyu ve sırası, sağda kaydırma
      çubuğu. Yazı tipi çekirdeğinkinin aynısıdır (Türkçe harfler dahil), iki kat büyütülür. `gezgin` senaryosu
      gerçek fare/klavye olaylarıyla dolaşır ve pencere piksellerini denetler
- [x] Dosya gezgininde önizleme: dosya açılınca ilk 16 KB'si aynı pencerede gösterilir. Geçerli UTF-8 ve denetim
      karakteri içermeyen (sekme, satır sonu dışında) içerik metindir: satırlar 38 harfte sarılır, Türkçe harfler
      çizilir; 16 KB sınırında yarım kalan çok baytlı harf kırpılır. Gerisi ikilidir: satır başına 8 bayt, onaltılık
      konum, baytlar ve yazdırılabilir karakterler. Oklar, Page Up/Down, Home/End ve tekerlek kaydırır; Esc,
      Backspace ya da Enter listeye döner (seçim ve kaydırma korunur). Okunamayan dosyada (`denetim.kayit` gibi)
      hata durum çubuğuna yazılır, liste açık kalır. Gezgin çıktı satırlarını tek yazmayla basar
- [x] Dosya gezgininde kopyalama ve silme (`calistir +ekran +yaz gezgin`): `c` seçili dosyayı panoya alır (dizin
      kopyalanmaz), `v` bulunulan dizine aynı adla yapıştırır; ad doluysa "zaten var" der, üzerine yazmaz. Kopya 4
      KB'lık parçalarla yapılır, yazma yarıda kalırsa yarım hedef silinir; bitince yeni dosya seçili gelir. Delete
      onay ister (`e` siler, başka tuş ya da tık iptal eder); boş olmayan dizin silinmez, `..` için onay sorulmaz.
      `+yaz` yoksa çekirdek reddeder, hata durum çubuğuna yazılır
- [x] Yeniden adlandırma: yeni çağrı `dosya_adlandir(yol, boy, ad, ad_boy)` (ABI sonuna eklendi, `+yaz` ister) aynı
      dizin içinde ad değiştirir. FAT32'de yeni ad önce yazılır (uzun ad girdileriyle, boy ve küme zinciri korunur),
      sonra eski girdi silinir; kesintide dosya kaybolmaz. Yalnız büyük/küçük harf değişikliği olur; başka girdinin
      adı (harf duyarsız) `HATA_VAR`. Salt okunur, açık (`HATA_MESGUL`), kök altındaki sistem dizinleri ve denetim
      kaydı adlandırılamaz; denetim kaydı denemesi kayda geçer. Gezginde `r`: durum çubuğu ad girişine döner (ad
      hazır gelir, Türkçe Q harfleri UTF-8 olarak eklenir), Enter uygular, Esc vazgeçer
- [x] Başka dizine taşıma: yeni çağrı `dosya_tasi(yol, boy, hedef, hedef_boy)` (ABI sonuna eklendi, `+yaz` ister)
      tam hedef yol alır, aynı aygıt içinde dosya ya da dizini taşır. FAT32'de adlandırmayla aynı sıra izlenir (önce
      yeni girdi, sonra eski girdi silinir); taşınan dizinin `..` girdisi yeni üste çevrilir (kök için 0). Dizin
      kendi altına taşınamaz (`HATA_DEGER`, `..` zinciri izlenerek denetlenir). RAM ile disk arası `HATA_AYGIT`
      (yeni kod, "baska aygit") döner. Gezginde `x` keser (dizin de olur), `v` kesilmişi taşır; başka aygıta dosya
      kopyalanıp kaynak silinir, kaynak silinemezse kopya geri alınır; dizin başka aygıta taşınmaz. `gezgintasi`
      senaryosu son disk durumunu host tarafında fsck ve `..` denetimiyle doğrular
- [x] Masaüstünden açma: masaüstünün sol üstünde (durum satırlarının altında) "Gezgin" simgesi. Pencere yöneticisinde
      masaüstüyle pencereler arasında ayrı, saydam bir katmandır; üstüne gelen pencere onu örter ve tıklamayı alır.
      İlk sol tık seçer (koyu zemin), seçiliye ikinci tık gezgini `/` dizininde açar; boş masaüstüne, pencereye ya da
      görev çubuğuna tıklamak seçimi kaldırır. Gezgin `+ekran` iznini her zaman alır; `+yaz` yalnızca kabuk o anda
      root oturumundaysa verilir (kabuktaki `calistir` kuralıyla aynı: yazma izni root ister). Gezgin zaten açıksa yenisi
      başlamaz, var olan penceresi öne gelir ve klavye ona geçer. `masaustu` senaryosu gerçek fare tıklamalarıyla iki
      yolu da dener (root değilken silme reddedilir, root iken silinir) ve simgenin piksellerini denetler
- [x] Komut geçmişi (`kernel/main.cpp`, satır görevi): yukarı ok önceki komutu, aşağı ok sonrakini getirir; en
      yeniden aşağı ok yarım yazılmış satırı geri koyar. QEMU penceresindeki klavyede ok tuşları, seri terminalde
      `ESC [ A/B` ve `ESC O A/B` dizileri. Son 32 komut; art arda aynı komut bir kez yazılır. Parola satırları ve
      çalışan sürecin girdisi geçmişe girmez, root'a giriş ve çıkışta geçmiş silinir. `gecmis` (seri) ve
      `gecmisk` (klavye) senaryoları
- [x] ScarletQuartz yolu: argümanla ya da "Taranacak yol:" istemiyle verilen yol aynı biçimde düzeltilir (başta `/`
      yoksa eklenir, çift ve sondaki `/` atılır); `.`/`..` gibi geçersiz yollar "tam yol yazin" iletisiyle reddedilir
- [x] RaidenIDE, ilk dilim (`user/programlar/raidenide.cpp`): kod dosyaları sistemde RaidenIDE ile açılır. Gezginde
      bir dosyaya Enter ya da ikinci tık önce `belge_ac` çağrısını dener: çekirdek uzantıya bakar (`.rai`, `.cpp`,
      `.hpp`, `.cc`, `.c`, `.h`, `.inc`, `.py`, `.rs`, `.js`, `.ts`, `.java`, `.ps1`, `.sh`, `.s`, `.asm`; büyük
      küçük harf fark etmez) ve `raidenide <yol>` sürecini başlatır. Yeni sürecin izinleri açanınkiyle kesişir
      (yalnızca `+ekran` ve `+yaz`); açan `+yaz` taşımıyorsa düzenleyici salt okunur açılır, izin yükselmez. Kod
      dışındaki dosyalar eskisi gibi önizlenir. Düzenleyici boyutlanır pencerede satır numaraları, etkin satır vurgusu
      ve RaidenScript, C ailesi, Python, kabuk renklendirmesi gösterir; ok tuşları, Home/End (Ctrl ile dosya başı/sonu),
      PgUp/PgDn, fare tıklaması ve tekerlek; Enter girintiyi korur, `:` (RaidenScript, Python) ya da `{` ile biten
      satırdan sonra dört boşluk ekler; Tab dört boşluk, boşlukların içindeki geri silme bir girinti adımı siler.
      Ctrl+S kaydeder (CRLF dosyalar CRLF kalır, olmayan dosya yeni oluşturulur), Esc çıkar; kaydedilmemiş
      değişiklik varsa ikinci Esc ister. Sınır 256 KB, ikili dosya açılmaz. Doğrudan:
      `calistir +ekran +yaz raidenide /disk/a.rai`. `raidenide` senaryosu gezginden açmayı, kaydedilen baytları
      disk imajından, salt okunur kipi ve renklendirmeyi piksel düzeyinde sınar
- [x] RaidenIDE ipuçları: Electron RaidenIDE'nin `derleme.js` içindeki kural tabanlı ipuçları düzenleyiciye taşındı ve
      her düzenlemede yeniden hesaplanır. Parantez yığını her kod dilinde çalışır (dizge ve yorum içi sayılmaz):
      kapanmamış açılışın satırı, fazladan kapanış, `(` ile açılıp `]` ile kapanan çift. RaidenScript'te ayrıca başka
      dillerden kaçan kalıplar (`let/var/const`, `def/function`, erişim belirteci, parantezli koşul, `{` ile açılan blok,
      `else if`, satır sonu `;`, eksik `:`; devam satırları atlanır), `True/False/None/null`, `&&`/`||`, ve tanımsız
      çağrıya Levenshtein uzaklığı en çok 2 olan ad önerisi (`prnt` → `print`, dosyadaki `fn`/`class`/atama adları
      dahil, `.` sonrası metotlar hariç). İpucu olan satırın oluğunda turuncu im, altta imlecin satırındaki ipucu ya
      da toplam; Ctrl+E sonraki ipuçlu satıra gider. Açılışta ve kayıtta ipuçları seri çıktıya da yazılır;
      `raidenide -d <dosya>` pencere açmadan yalnız denetler. Makine öğrenmesi yok: Electron RaidenIDE'de de model
      yoktu, ipuçları kural tabanlıydı. `raidenideipucu` senaryosu depodaki 58 geçerli `.rai` dosyasını yanlış alarm
      derlemi olarak koşar (hepsi 0 ipucu), hatalı örnekte 17 ipucunun tam listesini, Ctrl+E ve düzeltip kaydetmeyi sınar
- [x] RaidenIDE'den çalıştırma: Ctrl+R `.rai` dosyasını (değiştiyse önce kaydedip) `rs` ile çalıştırır, çıktı alt
      paneldeki son satırlarda ve seri çıktıda `raidenide: > ...` olarak akar; başlıkta çalışıyor / çıkış kodu /
      durduruldu görünür. Esc çalışan programı durdurur, sonraki Esc paneli kapatır. Çekirdekte üç yeni çağrı
      (`+ekran` ister): `calistir` beklemeden çocuk kimliği döner, `calistir_oku` yeni çıktıyı ve durumu verir,
      `calistir_durdur` öldürür. Çocuk sıfır yetenekle (dosya yazamaz, ağa çıkamaz) çalışır, çıktısı süreç başına
      4 KB'lık halkaya yazılır; halka dolunca `yaz` okunana dek bekler (geri basınç, çıktı kaybolmaz). Süreç başına
      tek çocuk; üst süreç biterse çocuğu da öldürülür. `raidenidecalistir` senaryosu çıktıyı, çıkış kodunu, salt
      okunur dosyada reddi, Esc ile ve pencere kapanınca durdurmayı ve 1500 satırlık çıktının eksiksiz sırasını sınar
- [x] Dosya gezgininde yeni klasör (`calistir +ekran +yaz gezgin`): `n` alttaki satırda "klasör adı: Yeni klasör"
      düzenleyicisini açar (bu ad doluysa "Yeni klasör 2", "Yeni klasör 3"...); Enter klasörü oluşturup seçer, Esc
      iptal eder. Boş ad, var olan ad ve `+yaz` olmayan gezgin reddedilir; diskte ve RAM'deki `/veri`'de çalışır.
      `gezginklasor` senaryosu bunları, iptalden ve oluşturmadan sonra `r`'nin yine adlandırdığını ve son diski
      ev sahibi fsck'siyle denetler
- [x] Dosya gezgininde yazarak arama: `/` durum çubuğunda "ara: _" düzenleyicisini açar, her harfte liste adında
      o metni içeren girdilere süzülür ve ilk eşleşme seçilir (büyük/küçük harf ve Türkçe harf duyarsız: "isik"
      hem "ışık.txt"i hem "IŞIK2.txt"i bulur). Süzme dizin okunurken yapılır, 256 girdi sınırını aşan dizinde de
      bulur. Düzenlerken oklar seçer; Enter süzgeci açık bırakır (durum çubuğunda "süzgeç: …"), Esc süzgeci kaldırıp
      seçimi bulunan dosyada tutar, boş düzenleyicide Backspace kapatır; dizin değişince süzgeç sıfırlanır, süzgeç
      açıkken Esc önce onu kaldırır. `gezginara` senaryosu bunları gerçek tuşlarla sınar
- [x] Dosya gezgininde uygulamayla açma: Enter ya da seçiliye tık dosyayı varsayılan uygulamasıyla açar. Kod
      dosyalarının yanında metin uzantıları da (.txt .md .log .json .csv .ini .cfg .conf .xml .html .css .yml .yaml
      .toml) RaidenIDE'de açılır; `/prog` altındaki gömülü program argümansız çalışır ve gezginin yalnızca
      `+ekran`/`+yaz` izinlerini alır (`+ag` gibi diğerleri geçmez; yalnızca çekirdeğe gömülü ELF'ler, `/prog`'a
      sonradan yazılan dosya değil). Bilinmeyen uzantı önizlenir. Boşluk her dosyayı önizler, önizlemede kapatır.
      `gezginac` senaryosu .txt'yi RaidenIDE'de açmayı, ikiliyi önizlemeyi ve `cpp_sinama`'yı çalıştırmayı sınar
- [x] Dosya gezgininde çoklu seçim: Shift+ok (ya da Shift+tık) çapadan imlece kadar aralığı, Ctrl+Boşluk (ya da
      Ctrl+tık) tek girdiyi işaretler; Ctrl+ok imleci işaretleri bozmadan taşır, Ctrl+A hepsini (`..` hariç)
      işaretler, düz ok/tık ve Esc işaretleri kaldırır. İşaretliler koyu kırmızı zeminle çizilir, durum çubuğu
      "N seçili" der. `c`/`x`/`v`/Delete işaretlilerin hepsine uygulanır: hatalı olan (var olan ad, kopyalanmak
      istenen dizin) atlanıp bildirilir, kesmede başarısız olanlar panoda kalır. Tıklama olayı artık basılı değiştiricileri
      taşır (`PencereOlayi.degistirici`). `gezgincoklu` senaryosu Ctrl/Shift basılıyken fare tıklamasını QEMU
      `sendkey ctrl 1500` ile tutarak sınar
- [x] Gerçek saat ve dosya tarihleri: çekirdek açılışta CMOS RTC'yi okur (güncelleme bitini bekler, iki okuma
      tutana dek yineler; BCD/ikili, 12/24 saat, yüzyıl yazmacı) ve saati "açılış anı + geçen ms" olarak tutar,
      böylece her dosya işleminde porta gidilmez. `saat` komutu tarihi yazar; `run.ps1` QEMU'yu
      `-rtc base=localtime` ile açar. FAT32 girdileri artık gerçek oluşma/yazma zamanı taşır (önceden sabit
      1980-01-01): yeni dosya ve klasör RTC zamanını alır, yazma ve kırpma yazma zamanını günceller, taşıma ve
      adlandırma eski zamanları korur. RAM dosya sistemi de oluşturma/yazma zamanını tutar. `DizinGirdisi`
      sonuna `zaman` (Unix saniyesi, 0 = bilinmiyor) eklendi
- [x] Dosya gezgininde tarih sütunu ve sıralama: ad ile boyut arasında tarih sütunu (dar pencerede
      `27.11.26`, 640 px ve üstünde `27.11.2026 13:45`), durum çubuğunda saniyesiyle tam tarih. `s` sıralamayı
      ad → tarih → boyut döndürür, `S` ters çevirir; dizinler hep önde, eşitlikte ad karar verir; durum çubuğu
      "sıra: tarih ters" der. `gezgintarih` senaryosu QEMU RTC'sini sabit bir ana kurar, ev sahibi aracıyla
      tarihli dosyalar koyar (`Fat32-DosyaKoy ... (Fat32-Zaman 2019 3 4 5 6 8)`), beş sıralamayı, kopyanın ve
      yeni klasörün RTC tarihini, taşımada korunan tarihi, `/veri`'deki dosyanın tarihini ve saatin açılıştan
      sonra ilerlediğini sınar; son diskte zaman alanlarını ev sahibi okur
- [x] Akıcı pencereler: çekirdek kullanıcı belleğini bayt bayt değil sayfa sayfa kopyalar (`memcpy`/`memset`
      `rep movsb/stosb`), bir pencere karesi TCG'de 170 ms'den 5 ms'ye, WHPX'te 0,6 ms'ye iner. Kare kopyası
      bitmeden karolar kirletilmez (`pencere::tazele`), birleştirici yarım kareyi göstermez; odak değişimi yalnız
      çerçeveyi yeniden birleştirir. RaidenIDE ve gezgin
      bekleyen olayları (tekerlek, tuş) boşaltıp tek kare çizer. Öz sınama tazelemenin sızmadığını ve gövdeye
      kırpıldığını, süreç öz sınaması fiziksel olarak bitişik olmayan iki sayfanın sınırını aşan kopyayı denetler.
      QEMU varsayılan olarak WHPX ile açılır (`run.ps1 -Hizlandirici`); aygıtlar QEMU'da taklit edildiğinden ev
      sahibi bir an duraksayabilir, bu yüzden açılıştaki PIT ölçümü 3 turun ortancasıdır ve zaman öz sınaması
      tutarsız sonuçta çökmeden önce 3 kez dener; SMP öz sınaması da AP tikini sabit süre sonra değil, en çok
      1 s içinde ilerlemesini bekleyerek denetler

### Faz 6 — Gerçek donanım (FreeDOS'lu bilgisayar)
Hedef: FreeDOS ile gelen bir bilgisayara kurulduğunda Windows ya da Linux'un eksikliğini hissettirmemek.
Çekirdek saf ve bağımsız kalır: Linux / BSD sürücü kodu taşınmaz, alt katmanda başka bir çekirdek yoktur.
Sürücüler yayımlanmış belirtimlerden yazılır ve önce QEMU'nun öykünmeli aygıtlarıyla (`qemu-xhci`,
`usb-kbd`, `usb-mouse`, `ahci`, `nvme`, `e1000e`, `intel-hda`) senaryo ve mutasyonla sınanır, sonra
gerçek makinede doğrulanır. Birbirinden bağımsız sürücüler ayrı oturumlarda paralel yazılabilir.
- [ ] USB: xHCI denetleyicisi, USB HID klavye ve fare (dizüstünde dokunmatik yüzey için sonra I2C-HID)
- [ ] Disk: AHCI (SATA) ve NVMe; GPT bölümleme, diske kuran kurulum programı, diskten açılış
- [ ] ACPI: kendi AML yorumlayıcısı; güç düğmesi, kapatma, kesme yönlendirmesi, pil, uyku
- [ ] Kablolu ağ: Intel (e1000e / I219) ve Realtek (RTL8111) kartları
- [ ] Ses: Intel HDA
- [ ] Wi-Fi (üretici firmware'i gerektiren yongalar için karar açık)
- [ ] RaidenWeb: kendi HTML / CSS / JS motoru ve tarayıcı
- [ ] Uygulamalar: arayüz araç takımı, ofis, medya; ekran kartı hızlandırması

## Derleme ve çalıştırma

```powershell
./build.ps1          # build/esp/EFI/BOOT/BOOTX64.EFI üretir
./run.ps1            # QEMU + OVMF ile açar; seri port bu terminal: çıktı buraya
                     # düşer, yazılan çekirdeğe gider (Ctrl-C kapatır);
                     # çözünürlük ekrana göre
./run.ps1 -Cozunurluk 1920x1080   # bu kutuya sığan en büyük mod
./run.ps1 -Bellek 8G -Disk 2G -Cekirdek 8   # ayarlar ayarlar.json'a yazılır, sonraki açılışlarda da geçerli
                     # (varsayılan 4G RAM, 256M disk, 4 çekirdek; disk küçültülmez, en çok 8 çekirdek)
./run.ps1 -Hizlandirici tcg   # varsayılan "otomatik": Windows donanım sanallaştırması (WHPX) varsa onu,
                     # yoksa yazılım taklidini (tcg, ~10 kat yavaş) kullanır; WHPX açılamazsa tcg'ye düşer
./run.ps1 -Ayarlar   # ayarları gösterir, QEMU'yu açmaz
./tools/boot-testi.ps1   # pencere açmadan başlatır, seri çıktıyı denetler,
                         # build/test/ekran.png'ye ekran görüntüsü alır
                         # (-Cozunurluk 1280x720: başka çözünürlükte dene;
                         #  -EkranBekle 3: görüntüyü 3 s daha geç al;
                         #  -EkranAdet 20: 150 ms arayla 20 kare, animasyon için;
                         #  RAIDEN_HIZLANDIRICI=whpx: WHPX ile koşar; -cpu max
                         #  yerine aynı korumalı qemu64 modeli kullanılır;
                         #  tüm takım WHPX altında da geçer, scarlet2 ret'teki
                         #  #GP'yi gerçek işlemci gibi ret komutunda bekler)
./tools/tum-testler.ps1  # tüm senaryolar: normal, 6 GB, klavye, seri, PCI, ağ, ping, TCP, süreç, yetenek, std, RaidenScript, dosya, FAT32, araçlar, ScarletQuartz (2 katman), Midas, denetim kaydı, sınama çağrısı, her çökme türü; her biri
                         # kendine özgü metinle doğrulanır
./tools/tum-testler.ps1 -Tekrar 10   # kararlılık: her senaryo 10 açılış,
                         # hata oranı + tik dağılımı, build/kararlilik.csv
python tools/klavye-denetle.py  # klavye tablosunu Windows'un Türkçe Q düzeniyle karşılaştırır
./tools/rs-beklenen.ps1  # betiklerin beklenen çıktısını yerli g++ derlemesinden üretir
./tools/android-derle.ps1  # AirBlade Android yardımcı uygulaması: build/android/airblade-yardimci.apk
                           # (Android SDK platforms;android-35 + build-tools;35.0.0, JDK 17; Gradle gerekmez)
```

Yardımcı uygulamayı telefona kurmak için telefonda "Geliştirici seçenekleri → USB hata ayıklama" açılır ve
`adb install build/android/airblade-yardimci.apk` çalıştırılır. Telefon ile bilgisayar aynı ağda olmalıdır:
`./run.ps1 -AirBlade` bilgisayarın 8443 portunu konuğa yönlendirir (Windows güvenlik duvarı bir kez izin
sorabilir), uygulamaya bilgisayarın yerel adresi (`ipconfig`, ör. 192.168.1.20) girilir.

Windows 11, ön planda olmayan QEMU'nun 1 ms zamanlayıcı isteğini birkaç saniye
sonra yok sayar ve misafirdeki 1000 Hz tik ~65 Hz'e düşer. `run.ps1` ve
`boot-testi.ps1` QEMU'yu bu güç kısıtlamasından çıkarır
(`tools/zamanlayici-cozunurlugu.ps1`).

Gerekenler: w64devkit (yükleyici), LLVM (clang + lld, çekirdek), QEMU.

## Klasör yapısı

```
boot/      UEFI yükleyici (C)
kernel/    çekirdek (C++ + asm)          — Faz 0 sonu
user/      kullanıcı tarafı: rt (başlangıç, syscall), cxx (istisna, öbek, sayı, konsol),
           std (başlıklar), programlar, rs (RaidenScript ve .rai araçları) — Faz 1-3
rs/        Rust bileşenleri              — Faz 3
tools/     host araçları (PowerShell, Python)
build/     derleme çıktısı (git'e girmez)
```
