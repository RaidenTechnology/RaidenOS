# Bütün açılış ve çökme senaryolarını sırayla koşar; her biri için seri
# çıktıda o senaryoya ÖZGÜ metni arar. "Sistem durduruldu" tek başına yetmez:
# yanlış sebeple çöken bir test de onu basar.
#
#   ./tools/tum-testler.ps1
#   ./tools/tum-testler.ps1 -Yalniz yigin,nx
#   ./tools/tum-testler.ps1 -Tekrar 10          # kararlılık: her senaryo 10 kez
#
# Tekrarlı koşuda her senaryo bir kez derlenir, kalan turlar aynı imajla açılır;
# böylece ölçülen şey derleme değil, açılışın kendisidir. Her tur bir satır
# olarak build\kararlilik.csv'ye yazılır (önce/sonra karşılaştırması için).

param([string[]]$Yalniz = @(), [int]$Tekrar = 1)

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot
. (Join-Path $PSScriptRoot "fat32.ps1")

# RaidenScript farkı: her betik sırayla çalışır, çıktısı aynı kaynağın yerli derlemesinin
# çıktısıyla bire bir aynı olmalı (user/rs/beklenen, tools/rs-beklenen.ps1 üretir).
# Kart senaryosunun COM2 portu calisma agacinin port tabanindan gelir (iki agac ayni anda kosabilsin).
$kart_port = $(if ($env:RAIDEN_PORT_TABANI) { [int]$env:RAIDEN_PORT_TABANI } else { 4455 }) + 3
$rs_girdi = ""
$rs_bekle = @()
foreach ($d in Get-ChildItem (Join-Path $kok "user\rs\beklenen") -Filter *.txt) {
    $rs_girdi += "rs $($d.BaseName).rai`r$([char]1)"
    $rs_bekle += [IO.File]::ReadAllText($d.FullName).Replace("`r", "")
}

$acilislar_farkli = {
    $m = [regex]::Match($metin, "rastgele ornek: ([0-9a-f]{64})")
    if (-not $m.Success) { "rastgele ornek: <64 onaltilik>"; return }
    $dosya = Join-Path $kok "build\test\rastgele-onceki-$($s.Ad).txt"
    if ((Test-Path $dosya) -and (Get-Content $dosya -Raw).Trim() -eq $m.Groups[1].Value) { "iki acilis ayni ornegi verdi" }
    Set-Content $dosya $m.Groups[1].Value
}

# AirBlade ozellik senaryolarinin ortak terminal girdisi, beklenen satirlari ve denetim kaydi
# (ozellik: Python istemcisi, yardimci: Android uygulamasinin Java protokol siniflari).
$ozellik_girdi = "calistir -o -o airblade`r$([char]1)calistir -o +dinle airblade`r" + "$([char]2)" * 2 + "fener ac`rozellikler`rbilmem`r" + "$([char]2)" * 6 +
                 "rahatsiz ac`rsessiz ac`rfener ac`r" + "$([char]2)" * 4 + "sessiz kapat`r" + "$([char]2)" * 4 + "fener kapat`rsessiz kapat`r" + "$([char]2)" * 5 +
                 "ozellikler`r" + "$([char]2)" * 2 + "cik`r$([char]1)calistir -o +dinle airblade`r" + "$([char]2)" * 2 + "$([char]4)$([char]1)ps`rdenetim`rbekle 2000`rbitti`r"
$ozellik_bekle = @("airblade: yardimci uygulama bagli degil", "airblade: ozellikler fener bilinmiyor, sessiz bilinmiyor, rahatsiz bilinmiyor",
                   "airblade: komutlar: ozellikler, fener|sessiz|rahatsiz ac|kapat, cik", "airblade: rahatsiz bu cihazda yok ya da izin verilmedi",
                   "airblade: sessiz zaten acik", "airblade: fener ac istendi", "airblade: cihaz telefon, Android 14, AirBlade 1,", "airblade: bitti",
                   "airblade +dinle: bitti, cikis 0", "kullanim: calistir [-o]", "seri satiri: bitti", "NOT:satir cok uzun", "NOT:Panik")
$ozellik_denetim = @("acildi, yukleme kapali", "10.0.2.2 eslendi", "10.0.2.2 cihaz telefon, Android 14, AirBlade 1", "fener ac istendi", "10.0.2.2 fener acildi",
                     "sessiz kapat istendi", "10.0.2.2 sessiz kapatilamadi", "fener kapat istendi", "sessiz kapat istendi", "10.0.2.2 sessiz istegi reddedildi",
                     "10.0.2.2 ozellik eski onay", "10.0.2.2 ozellik raporu bozuk", "10.0.2.2 eslenmeden /ozellik")
function Ozellik-Denetle([string[]]$ek, [string]$istemci) {
    Denetim-Karsilastir "airblade" @(($ozellik_denetim + $ek + @("kapandi", "acildi, yukleme kapali", "kapandi")) | ForEach-Object { "uygulama surec N (airblade) $_" })
    if (([regex]::Matches((Get-Content (Join-Path $kok "build\test\seri.log") -Raw), "airblade: bitti")).Count -ne 2) { "Ctrl+D ile ikinci AirBlade kapanmadi" }
    $g = Join-Path $kok "build\test\airblade-istemci.log"
    $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
    if ($t -notmatch $istemci) { "airblade istemcisi: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|istemci:|birim:" }) -join " / ") }
}

# Ad, -Test değeri, bellek, beklenen metin (hepsi aynı çıktıda geçmeli).
$senaryolar = @(
    @{ Ad = "normal";    Test = "";          Bellek = "512M"; Bekle = @("pmm oz sinama:", "ACPI tablolari okundu, 1 bolgeden 72 KB geri kazanildi; sayac ve buddy listeleri tutarli", "pmm oz sinama: buddy 0-10 derece bloklar hizali ve ortusmesiz; ", " sayfa ayrildi ve geri birakildi, bloklar ilk haline birlesti; ", "obek oz sinama:", "sanal adres alani yeniden kullanildi ve geri dondu.", "yigin oz sinama:", "Zamanlayici sinamasi:", "gorev oz sinama:", "ACPI      : XSDT", "ioapic oz sinama: ISO", "klavye oz sinama:", "yazi oz sinama: klavyenin yazabildigi ", "Klavye    : PS/2", "8086:29C0 ana kopru", "1234:1111 VGA", "framebuffer 00:01.0 BAR0", "Ag karti  : virtio-net yok", "kart oz sinama: halka 4095 bayt tutar", "Kart      : COM2 yok", "Disk      : virtio-blk yok", "fat32 oz sinama: agac", "paket oz sinama:", "ag yigini oz sinama:", "tcp oz sinama:", "Surecler  : syscall acik", "elf oz sinama:", "elf oz sinama:", "surec oz sinama:", "udp oz sinama:", "rastgele oz sinama:", "Rastgele  : ChaCha20; kaynak zamanlama (zayif)", "yakala oz sinama:", "SMP       : 4 cekirdek, BSP apic 0; 3 AP uyandi; trambolin @", "tlb oz sinama: AP eslemeyi onbellege aldi, BSP adresi tasidi; vurustan sonra AP yeni sayfayi gordu; kilit bekleyen AP de yanitladi", "kilit oz sinama: 4 cekirdek ayni anda: 20000 kilitli artirma, kayip yok; pmm 4 x 2000 ayir/birak, cakisma yok, bos sayfa geri dondu (", "smp oz sinama: 3 AP ayakta; APIC kimligi, CR0/CR3/CR4, EFER ve PAT BSP ile ayni; her birinin kendi GS blogu ve TSS'i var, 3 AP kendi tikini sayiyor", "gorev dagitimi oz sinama: 3 AP'de gorev kendi cekirdeginde calisti, BSP uyurken ilerledi; ilk AP'de 3 inatci gorev onlendi; AP'de 10 x 5 ms uyku; tik kapaliyken durtme IPI'si yeni gorevi baslatti ve uyuyani uyandirdi; donen halkaya 200 gorev kondu, hepsi calisti; yiginlar geri dondu (", "Cekirdek bekliyor") }
    @{ Ad = "bellek6g";  Test = "";          Bellek = "6G";   Bekle = @("4 GiB ustunden", "pmm oz sinama:", "ACPI tablolari okundu, 1 bolgeden 72 KB geri kazanildi; sayac ve buddy listeleri tutarli", "pmm oz sinama: buddy 0-10 derece bloklar hizali ve ortusmesiz; ", " sayfa ayrildi ve geri birakildi, bloklar ilk haline birlesti; ", "obek oz sinama:", "sanal adres alani yeniden kullanildi ve geri dondu.", "yigin oz sinama:", "Zamanlayici sinamasi:", "gorev oz sinama:", "ACPI      : XSDT", "ioapic oz sinama: ISO", "klavye oz sinama:", "Klavye    : PS/2", "8086:29C0 ana kopru", "1234:1111 VGA", "framebuffer 00:01.0 BAR0", "Ag karti  : virtio-net yok", "paket oz sinama:", "ag yigini oz sinama:", "tcp oz sinama:", "Surecler  : syscall acik", "surec oz sinama:", "Cekirdek bekliyor") }
    @{ Ad = "sayfa";     Test = "sayfa";     Bellek = "512M"; Bekle = @("Sayfa hatasi (#PF)", "sayfa yok, yazma, cekirdek") }
    @{ Ad = "derin";     Test = "derin";     Bellek = "512M"; Bekle = @("Sayfa hatasi (#PF)", "iz #15 ", "Sistem durduruldu."); EkranPiksel = @(@(8, 26, 240, 230, 230), @(9, 26, 48, 0, 8), @(8, 30, 48, 0, 8)) }
    @{ Ad = "sayfakucuk"; Test = "sayfa";    Bellek = "512M"; Cozunurluk = "800x600"; Bekle = @("Sayfa hatasi (#PF)", "Sistem durduruldu."); EkranPiksel = @(@(8, 26, 240, 230, 230), @(9, 26, 48, 0, 8), @(8, 30, 48, 0, 8), @(400, 500, 48, 0, 8)) }
    @{ Ad = "ud";        Test = "ud";        Bellek = "512M"; Bekle = @("Gecersiz komut (#UD)") }
    @{ Ad = "bolme";     Test = "bolme";     Bellek = "512M"; Bekle = @("Bolme hatasi (#DE)") }
    @{ Ad = "cift";      Test = "cift";      Bellek = "512M"; Bekle = @("Cift hata (#DF)") }
    @{ Ad = "panik";     Test = "panik";     Bellek = "512M"; Bekle = @("Panik    : kasitli panik testi"); EkranPiksel = @(@(16, 40, 240, 230, 230), @(16, 46, 240, 230, 230), @(12, 68, 240, 230, 230), @(12, 232, 240, 230, 230), @(16, 30, 48, 0, 8), @(60, 38, 240, 230, 230), @(68, 38, 48, 0, 8), @(640, 2, 255, 32, 0), @(640, 600, 48, 0, 8)) }
    @{ Ad = "kilitiki";  Test = "kilitiki";  Bellek = "512M"; Bekle = @("kilit: sinama ayni cekirdekte ikinci kez istendi", "Panik    : kilit: ozyinelemeli alma", "test_cokmesi") }
    @{ Ad = "gsbozuk";   Test = "gsbozuk";   Bellek = "512M"; Bekle = @("Not      : GS bir cekirdek blogunu gostermiyordu, onarildi", "Gorev    : ana", "Panik    : GS bozukken kasitli panik", "test_cokmesi") }
    @{ Ad = "ciftbirak"; Test = "ciftbirak"; Bellek = "512M"; Bekle = @("pmm: cift birakma") }
    @{ Ad = "ramdisi";   Test = "ramdisi";   Bellek = "512M"; Bekle = @("pmm: RAM olmayan sayfa") }
    @{ Ad = "null";      Test = "null";      Bellek = "512M"; Bekle = @("CR2=0x0000000000000010", "sayfa yok, okuma, cekirdek") }
    @{ Ad = "yazkod";    Test = "yazkod";    Bellek = "512M"; Bekle = @("koruma ihlali, yazma, cekirdek") }
    @{ Ad = "nx";        Test = "nx";        Bellek = "512M"; Bekle = @("koruma ihlali, okuma, cekirdek, komut okuma") }
    @{ Ad = "yigin";     Test = "yigin";     Bellek = "512M"; Bekle = @("Cift hata (#DF)", "cekirdek yigini tasti") }
    @{ Ad = "obekcift";  Test = "obekcift";  Bellek = "512M"; Bekle = @("-> cift birakma", "obek: bellek hatasi yakalandi") }
    @{ Ad = "obekuaf";   Test = "obekuaf";   Bellek = "512M"; Bekle = @("birakildiktan sonra yazilmis (use-after-free)") }
    @{ Ad = "obektasma"; Test = "obektasma"; Bellek = "512M"; Bekle = @("sayfa yok, yazma", "obekte eslenmemis adres") }
    @{ Ad = "kesmepanik"; Test = "kesmepanik"; Bellek = "512M"; Bekle = @("zamanlayici kesmesinde kasitli panik", "zamanlayici_kesmesi", "kesme_isle", "kesilen kod, vektor 48", "zaman::bekle_ms", "test_cokmesi") }
    @{ Ad = "kesmeyok";  Test = "kesmeyok";  Bellek = "512M"; Bekle = @("Isleyicisi olmayan kesme  vektor 153") }
    @{ Ad = "isyigini";  Test = "isyigini";  Bellek = "512M"; Bekle = @("Cift hata (#DF)", "is parcacigi yigini tasti", "16 KB)", "yigini_tasir", "test_cokmesi") }
    @{ Ad = "gorevpanik"; Test = "gorevpanik"; Bellek = "512M"; Bekle = @("Gorev    : panikci", "gorev icinde kasitli panik", "gorev_baslangic") }
    # Kilit baska gorevdeyken dokum beklememeli: beklerse makine sessizce donar.
    @{ Ad = "yazimpanik"; Test = "yazimpanik"; Bellek = "512M"; Bekle = @("kilit[]kilit", "xyz", "yazim kilidi tutulurken kasitli panik") }
    # Tuşlar QEMU monitöründen basılır: Türkçe harfler, Caps XOR Shift, AltGr, geri silme.
    # AltGr = "alt_r" (E0 38); QEMU'nun "altgr" adı PS/2'de hiç bayt üretmiyor.
    @{ Ad = "klavye";    Test = "";          Bellek = "512M"; Bekle = @("Klavye    : PS/2", "[U+0131 U+0049 U+0069 U+0130 U+015F U+011F U+00FC U+00F6 U+00E7 U+0020 U+0040 U+0027 U+002A U+0130 U+0131 U+20BA U+0069 U+0130 U+003C U+00C6 U+20BA U+0040]")
       Tuslar = @("i", "shift-i", "apostrophe", "shift-apostrophe", "semicolon", "bracket_left", "bracket_right", "comma", "dot", "spc", "alt_r-q", "shift-2", "minus", "caps_lock", "apostrophe", "shift-i", "caps_lock", "x", "backspace",
                  "alt_r-t", "alt_r-i", "shift-alt_r-i", "alt_r-grave_accent", "caps_lock", "alt_r-a", "caps_lock", "shift-alt_r-q", "ctrl-alt-t", "ctrl-alt-q", "ret") }
    # Olu tuslar (TR Q'da AltGr+g/s/u/virgul ve Shift+3), Num Lock kapaliyken tus takimi ok tusu olur;
    # kilit tuslari LED komutunu QEMU'ya gonderir, klavye komutu onaylanan LED durumunu yazar.
    @{ Ad = "olutus";    Test = "";          Bellek = "512M"; Bekle = @("Num Lock acik (LED onaylandi)", "[U+00EB U+00C9 U+00E0 U+00F1 U+00EE U+00B4 U+007E U+0078 U+0061 U+0035]", "klavye: Num Lock acik, Caps Lock kapali, Scroll Lock acik; LED scroll+num onayli; olu tus yok; kayip 0", "klavye`nklavye: Num Lock acik, Caps Lock kapali, Scroll Lock acik; LED scroll+num onayli; olu tus $([char]0xC2)$([char]0xB4); kayip 0`n")
       Tuslar = @("alt_r-bracket_left", "e", "alt_r-semicolon", "shift-e", "alt_r-backslash", "a", "alt_r-bracket_right", "n", "shift-3", "apostrophe", "alt_r-semicolon", "spc", "alt_r-bracket_right", "x", "alt_r-semicolon", "backspace", "a", "num_lock", "kp_4", "num_lock", "kp_5", "ret", "dur:300", "caps_lock", "scroll_lock", "caps_lock", "k", "l", "a", "v", "y", "e", "ret", "dur:500", "alt_r-semicolon", "dur:300"); SeriGirdi = "klavye`r$([char]1)bitti`r" }
    @{ Ad = "toplanma";  Test = "";          Bellek = "512M"; Bekle = @("Toplanma  : ", ", fark 0", "NOT:tampon yok", "seri satiri: bitti"); EkranYazi = $true
       SeriGirdi = "bitti`r" }
    @{ Ad = "toplanmag"; Test = "";          Bellek = "512M"; Bekle = @("Toplanma  : ", ", fark 0", "NOT:tampon yok", "seri satiri: bitti"); EkranYazi = $true
       Cozunurluk = "1920x1080"; QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0"); SeriGirdi = "bitti`r" }
    @{ Ad = "tamponsuz"; Test = "tamponsuz"; Bellek = "512M"; Bekle = @("Toplanma  : tampon yok", "NOT:, fark ", "NOT:birlestirici acik", "imlec: kapali", "pencere: birlestirici kapali", "seri satiri: bitti"); EkranYazi = $true
       SeriGirdi = "imlec`r$([char]1)pencere ac`r$([char]1)bitti`r" }
    @{ Ad = "imlec";     Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Bekle = @("imlec: 1256 20", "seri satiri: bitti")
       EkranPiksel = @(,@(1256, 20, 255, 240, 235)); Tuslar = @("mon:mouse_move 400 -300", "mon:mouse_move 216 -80")
       SeriGirdi = "bekle 1500`rimlec`rbitti`r" }
    @{ Ad = "imleckose"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Bekle = @("imlec: 0 0", "seri satiri: bitti")
       Tuslar = @("mon:mouse_move -400 -200", "mon:mouse_move -400 -200", "mon:mouse_move -400 -200"); SeriGirdi = "bekle 2500`rimlec`rbitti`r" }
    @{ Ad = "imleckos2"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Bekle = @("imlec: 1279 799", "seri satiri: bitti")
       Tuslar = @("mon:mouse_move 400 200", "mon:mouse_move 400 200", "mon:mouse_move 400 200"); SeriGirdi = "bekle 2500`rimlec`rbitti`r" }
    @{ Ad = "imlecgeri"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Bekle = @("imlec: 30 700", "seri satiri: bitti")
       EkranPiksel = @(@(21, 302, 10, 10, 18), @(30, 700, 255, 240, 235), @(31, 702, 230, 30, 42))
       Tuslar = @("dur:3000", "mon:mouse_move -400 -100", "mon:mouse_move -220 0", "dur:800", "mon:mouse_move 10 400"); SeriGirdi = "bekle 2000`rimlec`rbitti`r" }
    @{ Ad = "imleckydr"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Bekle = @("imlec: 1000 400", "seri satiri: bitti")
       EkranPiksel = @(@(1000, 400, 255, 240, 235), @(1005, 415, 255, 240, 235)); Tuslar = @("mon:mouse_move 360 0")
       SeriGirdi = "bekle 1500`rimlec`ryardim`ryardim`rbekle 500`rbitti`r" }
    @{ Ad = "imleckrg";  Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 60; Bekle = @("imlec: 266 292", "seri satiri: bitti")
       EkranPiksel = @(,@(266, 292, 255, 240, 235)); Tuslar = @("mon:mouse_move -374 -108")
       SeriGirdi = "bekle 9500`rimlec`rbitti`r" }
    @{ Ad = "imleccbk";  Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 60; Bekle = @("imlec: 400 40", "seri satiri: bitti")
       EkranPiksel = @(,@(400, 40, 255, 240, 235)); Tuslar = @("mon:mouse_move -240 -360")
       SeriGirdi = "bekle 1500`rimlec`rbekle 12000`rbitti`r" }
    # Pencere yöneticisi: masaüstü bellek tamponuna çizilir, birleştirici kirli karoları ekrana basar.
    # [char]6 ... [char]6 arası QEMU monitör komutudur (fare düğmesi ve hareketi seri satırların arasına girer).
    @{ Ad = "pencere";   Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 60
       Bekle = @("pencere oz sinama: 178 durum dogru", "Pencere   : birlestirici acik, 40x25 karo, gorev cubugu, gezgin simgesi`n", "pencere 1: terminal 722,118 540x666 kalici odak", "pencere 2: sistem 554,379 220x90 odak", "pencere 3: sistem 578,403 220x90 odak",
                 "pencere 2: sistem 10,300 220x90`n", "pencere 3: sistem 10,500 220x90 odak", "pencere 2: sistem 10,300 220x90 odak", "pencere 3 kapandi", "pencere: 9 yok", "pencere: 3 yok", "pencere: 1 kapatilamaz",
                 "pencere 4: sistem 602,427 220x90 odak", "pencere 4: sistem 1264,764 220x90 odak", "pencere 4: sistem -204,0 220x90 odak", "pencere 4: sistem -204,764 220x90 odak", "pencere tasi 4 100001 0`nkullanim: pencere [ac", "pencere tasi 2 10 300`npencere 2: sistem 10,300 220x90`nraiden> ", "kullanim: pencere [ac", "pencere 1: terminal 700,100 540x666 kalici`n", "seri satiri: bitti", "NOT:Panik")
       EkranPiksel = @(@(10, 300, 48, 22, 28), @(13, 325, 18, 18, 30), @(12, 502, 10, 10, 18), @(0, 0, 150, 20, 32), @(10, 60, 18, 18, 30), @(16, 0, 91, 1, 8), @(18, 328, 112, 112, 124), @(219, 311, 240, 230, 230),
                       @(700, 100, 48, 22, 28), @(708, 107, 240, 230, 230), @(1229, 111, 48, 22, 28), @(1262, 418, 10, 10, 18),
                       @(2, 790, 26, 14, 22), @(5, 790, 48, 22, 28), @(126, 790, 26, 14, 22), @(129, 790, 48, 22, 28), @(250, 790, 26, 14, 22), @(253, 790, 150, 20, 32), @(400, 790, 26, 14, 22), @(5, 784, 26, 14, 22), @(1230, 789, 255, 96, 80), @(1229, 789, 26, 14, 22))
       SeriGirdi = (("pencere", "pencere ac", "pencere ac", "pencere tasi 2 10 300", "pencere tasi 3 10 500", "pencere one 2", "pencere kapat 3", "pencere kapat 9", "pencere one 3", "pencere kapat 1", "pencere ac",
                     "pencere tasi 4 5000 5000", "pencere tasi 4 -100000 100000", "pencere tasi 4 100001 0", "pencere tasi 4 -5000 -5000", "pencere tasi", "pencere tasi 1 700 100", "pencere") -join "`r$([char]1)") + "`r$([char]1)bitti`r" }
    @{ Ad = "pencerefare"; Test = "";        Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 90
       Bekle = @("pencere 2: sistem 660,440 220x90 odak", "imlec: 770 480", "pencere 3: sistem 700,500 220x90 odak", "pencere 2: sistem 660,440 220x90`n", "pencere 3: sistem 700,500 220x90`n", "pencere 3 kapandi", "pencere: 2 yok",
                 "pencere 1: terminal 250,470 540x666 kalici odak", "pencere 1: terminal 300,490 540x666 kalici odak", "imlec: 820 500", "pencere 1: terminal 300,490 540x666 kalici`npencere 4: sistem 602,427 220x90 odak`nraiden> imlec`nimlec: 560 790", "pencere 4: sistem 602,427 220x90`npencere 1: terminal 300,490 540x666 kalici odak`nraiden> imlec`nimlec: 60 790", "seri satiri: bitti", "NOT:Panik")
       EkranPiksel = @(@(60, 790, 255, 240, 235), @(5, 790, 150, 20, 32), @(129, 790, 48, 22, 28), @(560, 790, 26, 14, 22))
       SeriGirdi = "pencere ac`r$([char]1)pencere tasi 2 560 390`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_move 100 50$([char]6)$([char]6)mouse_button 0$([char]6)$([char]6)mouse_move 30 30$([char]6)pencere`r$([char]1)imlec`r$([char]1)" +
                   "pencere ac`r$([char]1)pencere tasi 3 700 500`r$([char]1)pencere`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)pencere`r$([char]1)" +
                   "pencere kapat 3`r$([char]1)pencere tasi 2 560 472`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)pencere one 2`r$([char]1)" +
                   "pencere tasi 1 250 470`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_move 50 20$([char]6)$([char]6)mouse_button 0$([char]6)pencere`r$([char]1)imlec`r$([char]1)" +
                   "pencere ac`r$([char]1)$([char]6)mouse_move -260 290$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)pencere`r$([char]1)imlec`r$([char]1)" +
                   "$([char]6)mouse_move -500 0$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)pencere`r$([char]1)imlec`r$([char]1)bitti`r" }
    @{ Ad = "pencereg";  Test = "";          Bellek = "512M"; Cozunurluk = "1920x1080"; Sure = 60
       Bekle = @("Pencere   : birlestirici acik, 60x34 karo", "pencere 1: terminal 992,163 903x882 kalici`n", "pencere 2: sistem 843,515 298x114 odak", "seri satiri: bitti", "NOT:Panik"); EkranPiksel = @(@(843, 515, 150, 20, 32), @(846, 542, 18, 18, 30))
       SeriGirdi = "pencere ac`r$([char]1)pencere`r$([char]1)bitti`r" }
    # Halka 3 programi +ekran izniyle kendi penceresine cizer; cikinca ya da oldurulunce penceresi kapanir.
    @{ Ad = "ekran";     Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 90
       Bekle = @("pencere oz sinama: 178 durum dogru", "ekran_sinama: izin yok dogru", "raiden# pencere`npencere 1: terminal 722,118 540x666 kalici`npencere 2: sistem 554,379 220x90 odak`nraiden# ps`n", "ekran_sinama: bitti, cikis 0", "ekran_sinama +ekran: bitti, cikis 0",
                 "pencere 5: ciz?[31m 650,431 172x130 surec ", "(ekran_sinama): sonlandirildi`nraiden# pencere`npencere 1: terminal 722,118 540x666 kalici`npencere 2: sistem 554,379 220x90 odak`n", "pencere 7: ciz?[31m 698,479 172x130 surec ",
                 "ekran_sinama +ekran: olduruldu", "ekran_sinama +ekran: calisiyor", "ekran_sinama: olay bekliyor, pencere 9", "ekran_sinama: pencere kapaninca bekleme bitti",
                 "seri satiri: bitti", "NOT:$([char]27)[31m", "NOT:Panik", "NOT:ekran_sinama +ekran: bitti, cikis 3")
       EkranPiksel = @(@(704, 503, 0, 0, 64), @(863, 503, 255, 0, 64), @(704, 602, 0, 255, 64), @(853, 592, 238, 229, 64), @(859, 598, 255, 255, 255), @(863, 602, 255, 255, 255),
                       @(864, 598, 18, 18, 30), @(703, 503, 18, 18, 30), @(704, 502, 18, 18, 30))
       SeriGirdi = "pencere ac`rcalistir ekran_sinama yok`rbekle 1500`rcalistir +ekran ekran_sinama cik`rbekle 2000`rpencere`rps`rcalistir +ekran ekran_sinama kal`rbekle 2000`rpencere`r" +
                   "oldur ekran_sinama`rpencere`rcalistir +ekran ekran_sinama kal`rbekle 2000`rpencere`rps`rcalistir +ekran ekran_sinama olay`rbekle 1500`rpencere kapat 9`rbekle 1000`rbitti`r" }
    # Dosya gezgini: +ekran izniyle /disk'i dolasir; govde tiklamasi, tekerlek ve ondeki pencereye giden klavye olaylari surece iletilir.
    @{ Ad = "gezgin";    Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 180
       Hazirla = { $i = Join-Path $kok "build\test\gezgin.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "belgeler"; Fat32-DizinKoy $i "belgeler" "alt"
                   Fat32-DosyaKoy $i "not.txt" ([Text.Encoding]::ASCII.GetBytes("abcdefghijklmnopqrstuvwxyz0123")) "belgeler"; Fat32-DizinKoy $i "" "cok"
                   foreach ($k in 1..15) { Fat32-DosyaKoy $i ("dosya{0:D2}" -f $k) (New-Object byte[] ($k * 100)) "cok" }
                   $b = New-Object byte[] 5000; for ($k = 0; $k -lt 5000; $k++) { $b[$k] = $k % 256 }; Fat32-DosyaKoy $i "b.bin" $b
                   $tr = -join [char[]](0x11F, 0xFC, 0x15F, 0x131, 0xF6, 0xE7, 0x20, 0x11E, 0xDC, 0x15E, 0x130, 0xD6, 0xC7)
                   $m = "a cay agaci yetisir`n`n$tr " + ("-" * 24) + "bitti`nson satir`r`n" + (("x" * 63 + "`n") * 254) + ("y" * 39) + [char]0x15F + "`n"
                   Fat32-DosyaKoy $i "$([char]0xC7)ay A$([char]0x11F)ac$([char]0x131).txt" ([Text.Encoding]::UTF8.GetBytes($m)) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezgin.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("pencere oz sinama: 178 durum dogru", "gezgin: pencere: izin yok", "gezgin: /yok: dosya yok", "gezgin: /disk/belgeler 2 girdi", "gezgin: /disk/belgeler/not.txt 30 bayt, metin 1 satir`n",
                 "gezgin: /disk/cok 15 girdi", "gezgin: /disk/cok/dosya04 400 bayt, ikili`n", " 16386 bayt, metin 259 satir, ilk 16383 bayt`n", "gezgin: /disk/b.bin 5000 bayt, ikili`n", "gezgin: denetim.kayit: izin yok", "gezgin: pano bos`n", "gezgin: betik: bu bir dizin`n", "gezgin: betik: izin yok`n", "gezgin: betik -> betikx: izin yok`n", "gezgin: betik -> betik$([char]0xC3)$([char]0xA7): izin yok`n", "gezgin: panoda /disk/belgeler/not.txt`n", "gezgin: not.txt: zaten var`n",
                 "gezgin: /disk/belgeler/alt 0 girdi`n", "gezgin: kopyalandi /disk/belgeler/not.txt -> /disk/belgeler/alt/not.txt 30 bayt`ngezgin: /disk/belgeler/alt 1 girdi`n",
                 "gezgin: /disk/belgeler/alt/not.txt 30 bayt, metin 1 satir`n", "gezgin: silme iptal`n", "gezgin: silindi /disk/belgeler/alt/not.txt`ngezgin: /disk/belgeler/alt 0 girdi`n",
                 "gezgin: silindi /disk/belgeler/alt`ngezgin: /disk/belgeler 1 girdi`n", "gezgin: panoda /disk/b.bin`n",
                 "gezgin: kopyalandi /disk/b.bin -> /disk/belgeler/b.bin 5000 bayt`ngezgin: /disk/belgeler 2 girdi`n", "gezgin: /disk/belgeler/b.bin 5000 bayt, ikili`n",
                 "gezgin: adlandirildi /disk/belgeler/b.bin -> kopya.bin`ngezgin: /disk/belgeler 2 girdi`n", "gezgin: kopya.bin -> not.txt: zaten var`n",
                 "gezgin: adlandirma iptal`n", "gezgin: denetim.kayit -> denetim.kayitx: izin yok`n",
                 "gezgin +yaz +ekran: bitti, cikis 0`n",
                 "pencere 5: gezgin 640,20 492x366 boyutlanir surec ", "pencere 6: gezgin 640,400 492x366 boyutlanir surec ", "gezgin: pencere kapatildi", "gezgin: / 5 girdi", "gezgin: cikildi",
                 "gezgin +ekran: bitti, cikis 1`n", "gezgin +ekran: bitti, cikis 0`n", "gezgin +ekran: calisiyor`n", "seri satiri: bitti", "NOT:Panik", "NOT:gezgin: olay", "NOT:gezgin: ..:")
       EkranPiksel = @(@(107, 126, 48, 22, 28), @(107, 150, 18, 18, 30), @(107, 174, 150, 20, 32), @(107, 222, 23, 23, 31), @(107, 438, 26, 14, 22), @(583, 210, 90, 48, 64), @(583, 190, 18, 18, 30), @(583, 425, 18, 18, 30),
                     @(656, 76, 240, 230, 230), @(652, 76, 18, 18, 30), @(1046, 102, 18, 18, 30), @(652, 144, 240, 230, 230), @(1116, 359, 26, 14, 22), @(1123, 70, 90, 48, 64), @(702, 120, 240, 230, 230), @(728, 62, 240, 230, 230),
                     @(1000, 456, 112, 112, 124), @(690, 458, 255, 96, 80), @(676, 452, 255, 96, 80), @(712, 452, 240, 230, 230), @(1116, 739, 26, 14, 22))
       SeriGirdi = "calistir gezgin /disk`r$([char]1)bekle 1000`r$([char]1)calistir +ekran gezgin /yok`r$([char]1)bekle 1000`r$([char]1)calistir +ekran gezgin /disk/belgeler`r$([char]1)bekle 1500`r$([char]1)$([char]6)mouse_move 260 -150$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 800`r$([char]1)calistir +ekran gezgin /disk`r$([char]1)bekle 1500`r$([char]1)pencere`r$([char]1)pencere tasi 3 100 100`r$([char]1)$([char]6)mouse_move -700 -66$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 300`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 800`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey spc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)bekle 800`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)mouse_move 0 0 -1$([char]6)bekle 300`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 300`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)$([char]6)mouse_move 0 24$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)$([char]6)mouse_move 0 -24$([char]6)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)calistir +ekran gezgin /`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey v$([char]6)$([char]6)sendkey c$([char]6)bekle 500`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 500`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey dot$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey dot$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)calistir +ekran gezgin /disk`r$([char]1)bekle 1500`r$([char]1)pencere tasi 5 640 20`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey spc$([char]6)bekle 800`r$([char]1)calistir +ekran gezgin /disk`r$([char]1)bekle 1500`r$([char]1)pencere tasi 6 640 400`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey pgdn$([char]6)$([char]6)mouse_move 600 300$([char]6)$([char]6)mouse_move 0 0 -1$([char]6)bekle 800`r$([char]1)calistir +ekran +yaz gezgin /disk/belgeler`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey c$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey h$([char]6)bekle 500`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 800`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 800`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey c$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey k$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey y$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey slash$([char]6)$([char]6)sendkey b$([char]6)$([char]6)sendkey apostrophe$([char]6)$([char]6)sendkey n$([char]6)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey n$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey slash$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey r$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)pencere`r$([char]1)ps`r$([char]1)$([char]6)mouse_move -200 0$([char]6)bekle 800`r$([char]1)bitti`r" }
    # Gezginde yeni klasor: n ad duzenleyicisini "Yeni klasor" (varsa 2, 3, ...) ile acar, Enter olusturup secer, Esc iptal eder;
    # iptal ya da olusturmadan sonra r yine adlandirir; bos ad, var olan ad ve +yaz olmayan gezgin reddedilir; bos dizinde ve RAM'deki /veri'de de calisir. Son durum host fsck ile denetlenir.
    @{ Ad = "gezginklasor"; Test = "";      Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\gezginklasor.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "Yeni klas$([char]0xF6)r"; Fat32-DosyaKoy $i "a.txt" ([Text.Encoding]::ASCII.GetBytes("a")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezginklasor.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: klasor olusturuldu /disk/Yeni klas$([char]0xF6)r 2`ngezgin: /disk ", "gezgin: klasor olusturuldu /disk/abc`ngezgin: /disk ", "gezgin: /disk/abc 0 girdi`n",
                 "gezgin: klasor olusturuldu /disk/abc/Yeni klas$([char]0xF6)r`ngezgin: /disk/abc 1 girdi`n", "gezgin: bos ad: gecersiz deger`n", "gezgin: klasor iptal`n", "gezgin: adlandirildi /disk/abc/Yeni klas$([char]0xF6)r -> d`n", "gezgin: abc: zaten var`n",
                 "gezgin +yaz +ekran: bitti, cikis 0`n", "gezgin: Yeni klas$([char]0xF6)r 3: izin yok`n", "gezgin: klasor olusturuldu /veri/Yeni klas$([char]0xF6)r`ngezgin: /veri ", "gezgin: adlandirildi /veri/Yeni klas$([char]0xF6)r -> v`n",
                 "seri satiri: bitti", "NOT:Panik", "NOT:klasor olusturuldu /disk/Yeni klas$([char]0xF6)r 3", "NOT:klasor olusturuldu /disk/`n", "NOT:klasor olusturuldu /disk/abc/d", "NOT:klasor olusturuldu /veri/v")
       BekleSonra = {
           $i = Join-Path $kok "build\test\gezginklasor.img"
           $h = @(Fat32-Denetle $i); if ($h.Count) { "fsck: $($h -join '; ')" }
           $v = Fat32-Ac $i; $hh = @(); $kokg = Fat32-Dizin $v $v.Kok ([ref]$hh)
           foreach ($a in @("Yeni klas$([char]0xF6)r", "Yeni klas$([char]0xF6)r 2", "abc")) { if (-not ($kokg | Where-Object { $_.Ad -ceq $a -and $_.Dizin })) { "kokte $a dizini yok" } }
           if ($kokg | Where-Object { $_.Ad -ceq "Yeni klas$([char]0xF6)r 3" }) { "izinsiz gezgin klasor olusturdu" }
           $abc = $kokg | Where-Object { $_.Ad -ceq "abc" } | Select-Object -First 1
           if ($abc) { $ag = Fat32-Dizin $v $abc.Ilk ([ref]$hh); if (-not ($ag | Where-Object { $_.Ad -ceq "d" -and $_.Dizin }) -or ($ag | Where-Object { $_.Ad -ceq "Yeni klas$([char]0xF6)r" })) { "abc altinda yalniz d dizini olmali" } }
       }
       EkranPiksel = @(@(478, 630, 240, 230, 230), @(493, 630, 240, 230, 230), @(600, 636, 26, 14, 22))
       SeriGirdi = "calistir +ekran +yaz gezgin /disk`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey n$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey b$([char]6)$([char]6)sendkey c$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 400`r$([char]1)$([char]6)sendkey n$([char]6)bekle 400`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 400`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey d$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey b$([char]6)$([char]6)sendkey c$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 400`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)calistir +ekran gezgin /disk`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey n$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 400`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)calistir +ekran +yaz gezgin /veri`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey n$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey r$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey v$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # Gezginde kes/yapistir: ayni diskte dogrudan tasima, dizinin kendi altina tasinmamasi, denetim kaydi korumasi,
    # RAM ile disk arasinda kopyala+sil, salt okunur kaynakta kopyanin geri alinmasi; son durum host fsck ile denetlenir.
    @{ Ad = "gezgintasi"; Test = "";        Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\gezgintasi.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "belgeler"; Fat32-DizinKoy $i "" "k"
                   Fat32-DosyaKoy $i "not.txt" ([Text.Encoding]::ASCII.GetBytes("abcdefghijklmnopqrstuvwxyz0123")) "belgeler"
                   Fat32-DosyaKoy $i "ic.txt" ([Text.Encoding]::ASCII.GetBytes("ic")) "k"; Fat32-DosyaKoy $i "a.txt" ([Text.Encoding]::ASCII.GetBytes("tasinacak dosya")); Fat32-DosyaKoy $i "Kilit.txt" ([Text.Encoding]::ASCII.GetBytes("k")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezgintasi.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: kesildi /disk/a.txt`n", "gezgin: a.txt: zaten var`n", "gezgin: tasindi /disk/a.txt -> /disk/belgeler/a.txt`ngezgin: /disk/belgeler 2 girdi`n", "gezgin: pano bos`n",
                 "gezgin: kesildi /disk/k`n", "gezgin: tasindi /disk/k -> /disk/belgeler/k`ngezgin: /disk/belgeler 3 girdi`n", "gezgin: kesildi /disk/belgeler`n", "gezgin: /disk/belgeler/k 1 girdi`n", "gezgin: belgeler: gecersiz deger`n",
                 "gezgin: kesildi /disk/denetim.kayit`n", "gezgin: denetim.kayit: izin yok`n", "gezgin: kesildi /disk/belgeler/not.txt`n",
                 "gezgin: tasindi /disk/belgeler/not.txt -> /veri/not.txt 30 bayt`ngezgin: /veri 1 girdi`n", "gezgin: kesildi /veri/not.txt`n",
                 "gezgin: tasindi /veri/not.txt -> /disk/not.txt 30 bayt`n", "gezgin: belgeler: baska aygit`n", "gezgin: kesildi /betik/", ": izin yok`n",
                 "dosya_sinama: kilit tutuluyor", "gezgin: kesildi /disk/Kilit.txt`n", "gezgin: Kilit.txt: mesgul`n", "gezgin +yaz +ekran: bitti, cikis 0`n", "dosya_sinama +yaz: olduruldu", "seri satiri: bitti", "NOT:Panik", "NOT:gezgin: tasindi /betik", "NOT:gezgin: tasindi /disk/belgeler ->", "NOT:gezgin: tasindi /disk/denetim", "NOT:gezgin: kesildi /disk/..")
       BekleSonra = {
           $i = Join-Path $kok "build\test\gezgintasi.img"
           $h = @(Fat32-Denetle $i); if ($h.Count) { "fsck: $($h -join '; ')" }
           $a = Fat32-DosyaOku $i "belgeler/a.txt"; if ($null -eq $a -or [Text.Encoding]::ASCII.GetString($a) -cne "tasinacak dosya") { "belgeler/a.txt yanlis" }
           $c = Fat32-DosyaOku $i "belgeler/k/ic.txt"; if ($null -eq $c -or [Text.Encoding]::ASCII.GetString($c) -cne "ic") { "belgeler/k/ic.txt yanlis" }
           $n = Fat32-DosyaOku $i "not.txt"; if ($null -eq $n -or [Text.Encoding]::ASCII.GetString($n) -cne "abcdefghijklmnopqrstuvwxyz0123") { "not.txt koke donmedi" }
           $v = Fat32-Ac $i; $hh = @(); $kokg = Fat32-Dizin $v $v.Kok ([ref]$hh)
           if (-not ($kokg | Where-Object { $_.Ad -ceq "Kilit.txt" })) { "kilitli dosya kayboldu" }; if ($kokg | Where-Object { $_.Ad -ceq "a.txt" -or $_.Ad -ceq "k" -or $_.Ad -like "*.rai" }) { "kokte eski ya da yarim girdi kaldi" }
           $b = $kokg | Where-Object { $_.Ad -ceq "belgeler" } | Select-Object -First 1
           $bg = Fat32-Dizin $v $b.Ilk ([ref]$hh)
           if ($bg | Where-Object { $_.Ad -ceq "not.txt" }) { "belgeler/not.txt kaldi" }
           $kd = $bg | Where-Object { $_.Ad -ceq "k" } | Select-Object -First 1
           $u = (Fat32-Dizin $v $kd.Ilk ([ref]$hh)) | Where-Object { $_.Kisa -ceq "..         " } | Select-Object -First 1
           if (-not $u -or $u.Ilk -ne $b.Ilk) { "k dizininin .. girdisi guncellenmedi" }
       }
       SeriGirdi = "calistir +yaz dosya_sinama tut /disk/Kilit.txt`r$([char]1)bekle 1000`r$([char]1)calistir +ekran +yaz gezgin /disk`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey x$([char]6)$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey ret$([char]6)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey end$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey x$([char]6)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey up$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey end$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey home$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey x$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 500`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)oldur dosya_sinama`r$([char]1)ps`r$([char]1)bitti`r" }
    # Gezginde / ile suzme: her harfte liste adinda metni iceren girdilere suzulur (buyuk/kucuk harf ve Turkce harf duyarsiz,
    # isik = $([char]0x131)$([char]0x15F)$([char]0x131)k = I$([char]0x15E)IK), oklar duzenlerken secer, Enter suzgeci acik birakir, bos duzenleyicide Backspace onu kapatir, dizin degisince suzgec sifirlanir, suzgec acikken Esc once suzgeci kaldirip secimi korur, sonra pencereyi kapatir.
    @{ Ad = "gezginara"; Test = "";         Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\gezginara.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "Raporlar"; Fat32-DosyaKoy $i "ocak.txt" ([Text.Encoding]::ASCII.GetBytes("o")) "Raporlar"
                   foreach ($d in @(@("rapor.txt", "r"), @("Resim.png", "png"), @("not.txt", "n"), @("$([char]0x131)$([char]0x15F)$([char]0x131)k.txt", "isik`n"), @("I$([char]0x15E)IK2.txt", "ii"))) { Fat32-DosyaKoy $i $d[0] ([Text.Encoding]::ASCII.GetBytes($d[1])) } }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezginara.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: /disk 2 girdi, suzgec apor`n", "gezgin: /disk/Raporlar 1 girdi`n", "gezgin: /disk 2 girdi, suzgec isik`n",
                 "gezgin: /disk/$([char]0x131)$([char]0x15F)$([char]0x131)k.txt 5 bayt, metin 1 satir`n", "gezgin: /disk 0 girdi, suzgec zzz`n", "gezgin: /disk 0 girdi, suzgec z`n", "gezgin: /disk 1 girdi, suzgec Not`n", "gezgin: /disk/not.txt 1 bayt, metin 1 satir`n", "gezgin: /disk/rapor.txt 1 bayt, metin 1 satir`n", "gezgin: / ",
                 "gezgin: cikildi`n", "gezgin +ekran: bitti, cikis 0`n", "seri satiri: bitti", "NOT:Panik", "NOT:gezgin: /disk/Raporlar 1 girdi, suzgec", "NOT:gezgin: /disk/Raporlar 0")
       SeriGirdi = "calistir +ekran gezgin /disk`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey r$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 800`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey apostrophe$([char]6)$([char]6)sendkey s$([char]6)$([char]6)sendkey apostrophe$([char]6)$([char]6)sendkey k$([char]6)bekle 400`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey z$([char]6)$([char]6)sendkey z$([char]6)$([char]6)sendkey z$([char]6)bekle 400`r$([char]1)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 500`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 800`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey shift-n$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey t$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey spc$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey spc$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # Gezginde uygulamayla acma: Enter metin dosyasini (.txt) RaidenIDE'de acar, bilinmeyen uzantiyi onizler, /prog
    # altindaki gomulu programi gezginin +ekran/+yaz izinlerinin alt kumesiyle (+ag gecmez) argumansiz calistirir; Bosluk her dosyayi onizler, onizlemede kapatir.
    @{ Ad = "gezginac"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\gezginac.img"; Fat32-Bicimle $i 128 2
                   Fat32-DosyaKoy $i "notlar.txt" ([Text.Encoding]::ASCII.GetBytes("merhaba`n")); Fat32-DosyaKoy $i "resim.bin" ([byte[]](0, 1, 2, 255)) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezginac.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: raidenide ile acildi /disk/notlar.txt (surec ", "gezgin: /disk/notlar.txt 8 bayt, metin 1 satir`n", "gezgin: /disk/resim.bin 4 bayt, ikili`n",
                 "gezgin: / ", "gezgin: /prog ", "gezgin: /prog/cpp_sinama ", "gezgin: calistirildi /prog/cpp_sinama (surec ", "C++ ve ELF, halka 3'te calisiyor",
                 "cpp_sinama +ekran: bitti, cikis 0`n", "gezgin: cikildi`n", "seri satiri: bitti",
                 "NOT:Panik", "NOT:raidenide ile acildi /disk/resim.bin", "NOT:raidenide ile acildi /prog", "NOT:cpp_sinama +ekran +yaz", "NOT:cpp_sinama +ag")
       SeriGirdi = "calistir +ekran +ag gezgin /disk`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey n$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey l$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey r$([char]6)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 1500`r$([char]1)oldur raidenide`r$([char]1)bekle 800`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 600`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey r$([char]6)$([char]6)sendkey e$([char]6)$([char]6)sendkey s$([char]6)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 600`r$([char]1)$([char]6)sendkey esc$([char]6)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 600`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey r$([char]6)$([char]6)sendkey o$([char]6)$([char]6)sendkey g$([char]6)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 600`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey c$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 600`r$([char]1)$([char]6)sendkey spc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # Gezginde coklu secim: Shift+ok araligi capadan isaretler, Ctrl+ok imleci isaret bozmadan tasir, Ctrl+Bosluk tek girdiyi,
    # Ctrl+A hepsini (.. haric) isaretler; Esc once isaretleri kaldirir. Kopyala/kes/yapistir/sil isaretlilerin hepsine uygulanir,
    # hatali olan atlanir ve kesmede panoda kalir. Shift/Ctrl basiliyken tiklama (QEMU sendkey ile tutulur) araligi ve tek isareti degistirir.
    @{ Ad = "gezgincoklu"; Test = "";       Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 150
       Hazirla = { $i = Join-Path $kok "build\test\gezgincoklu.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "hedef"
                   foreach ($d in @(@("a.txt", "a"), @("b.txt", "bb"), @("c.txt", "ccc"), @("d.txt", "dddd"))) { Fat32-DosyaKoy $i $d[0] ([Text.Encoding]::ASCII.GetBytes($d[1])) } }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/gezgincoklu.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: /disk 4 girdi, suzgec .txt`n", "gezgin: isaretli 2`n", "gezgin: isaretli 3`n", "gezgin: panoda 3 oge /disk`n", "gezgin: isaretli 0`n", "gezgin: /disk 1 girdi, suzgec hedef`n", "gezgin: /disk/hedef 0 girdi`n", "gezgin: kopyalandi /disk/b.txt -> /disk/hedef/b.txt 2 bayt`ngezgin: kopyalandi /disk/c.txt -> /disk/hedef/c.txt 3 bayt`ngezgin: kopyalandi /disk/d.txt -> /disk/hedef/d.txt 4 bayt`ngezgin: /disk/hedef 3 girdi`n", "gezgin: b.txt: zaten var`ngezgin: c.txt: zaten var`ngezgin: d.txt: zaten var`n", "gezgin: isaretli 3`n", "gezgin: isaretli 2`n", "gezgin: silindi /disk/hedef/b.txt`ngezgin: silindi /disk/hedef/d.txt`ngezgin: /disk/hedef 1 girdi`n", "gezgin: /disk 4 girdi, suzgec .txt`n", "gezgin: isaretli 1`n", "gezgin: isaretli 2`n", "gezgin: kesildi 2 oge /disk`n", "gezgin: isaretli 0`n", "gezgin: /disk/hedef 1 girdi`n", "gezgin: ..: bu bir dizin`n", "gezgin: tasindi /disk/a.txt -> /disk/hedef/a.txt`ngezgin: c.txt: zaten var`ngezgin: /disk/hedef 2 girdi`n", "gezgin: silindi /disk/hedef/c.txt`ngezgin: /disk/hedef 1 girdi`n", "gezgin: tasindi /disk/c.txt -> /disk/hedef/c.txt`ngezgin: /disk/hedef 2 girdi`n", "gezgin: pano bos`n", "imlec: 0 0`n", "imlec: 150 180`n", "gezgin: isaretli 2`n", "gezgin: isaretli 1`n", "gezgin: silindi /disk/hedef/c.txt`ngezgin: /disk/hedef 1 girdi`n", "gezgin: isaretli 1`n", "gezgin: panoda /disk/hedef/a.txt`n", "gezgin: isaretli 0`n", "gezgin: cikildi`n", "gezgin +yaz +ekran: bitti, cikis 0`n", "pencere: acilamadi (en cok 8 pencere)`n", "pencere 8: sistem ", "seri satiri: bitti", "NOT:Panik", "NOT:gezgin: silindi /disk/b.txt", "NOT:gezgin: silindi /disk/d.txt", "NOT:gezgin: silindi /disk/hedef/a.txt", "NOT:oge /disk/hedef", "NOT:raidenide ile acildi", "NOT:kopyalandi /disk/a.txt", "NOT:gezgin: isaretli 4")
       BekleSonra = {
           $i = Join-Path $kok "build\test\gezgincoklu.img"
           $h = @(Fat32-Denetle $i); if ($h.Count) { "fsck: $($h -join '; ')" }
           $v = Fat32-Ac $i; $hh = @(); $kokg = Fat32-Dizin $v $v.Kok ([ref]$hh)
           $k = @($kokg | Where-Object { $_.Ad -like "*.txt" } | ForEach-Object { $_.Ad } | Sort-Object); if (($k -join ",") -cne "b.txt,d.txt") { "kok yanlis: $($k -join ',')" }
           $hd = $kokg | Where-Object { $_.Ad -ceq "hedef" } | Select-Object -First 1
           $hg = @((Fat32-Dizin $v $hd.Ilk ([ref]$hh)) | Where-Object { $_.Ad -ne "." -and $_.Ad -ne ".." } | ForEach-Object { $_.Ad }); if (($hg -join ",") -cne "a.txt") { "hedef yanlis: $($hg -join ',')" }
           $a = Fat32-DosyaOku $i "hedef/a.txt"; if ($null -eq $a -or [Text.Encoding]::ASCII.GetString($a) -cne "a") { "hedef/a.txt yanlis" }
       }
       SeriGirdi = "calistir +ekran +yaz gezgin /disk`r$([char]1)bekle 1500`r$([char]1)pencere`r$([char]1)pencere tasi 2 100 100`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey slash$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey t$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-down$([char]6)bekle 300`r$([char]1)$([char]6)sendkey shift-down$([char]6)bekle 300`r$([char]1)$([char]6)sendkey shift-down$([char]6)bekle 300`r$([char]1)$([char]6)sendkey c$([char]6)bekle 400`r$([char]1)$([char]6)sendkey up$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey h$([char]6)$([char]6)sendkey e$([char]6)$([char]6)sendkey d$([char]6)$([char]6)sendkey e$([char]6)$([char]6)sendkey f$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey v$([char]6)bekle 600`r$([char]1)$([char]6)sendkey ctrl-a$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-up$([char]6)$([char]6)sendkey ctrl-spc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey delete$([char]6)bekle 300`r$([char]1)$([char]6)sendkey e$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 800`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey slash$([char]6)$([char]6)sendkey t$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey t$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-spc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-down$([char]6)$([char]6)sendkey ctrl-down$([char]6)$([char]6)sendkey ctrl-spc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey x$([char]6)bekle 400`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey shift-7$([char]6)$([char]6)sendkey h$([char]6)$([char]6)sendkey e$([char]6)$([char]6)sendkey d$([char]6)$([char]6)sendkey e$([char]6)$([char]6)sendkey f$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey c$([char]6)bekle 300`r$([char]1)$([char]6)sendkey v$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey down$([char]6)bekle 300`r$([char]1)$([char]6)sendkey delete$([char]6)bekle 300`r$([char]1)$([char]6)sendkey e$([char]6)bekle 800`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey v$([char]6)bekle 500`r$([char]1)$([char]6)mouse_move -500 -500$([char]6)$([char]6)mouse_move -500 -500$([char]6)bekle 500`r$([char]1)imlec`r$([char]1)$([char]6)mouse_move 150 180$([char]6)bekle 500`r$([char]1)imlec`r$([char]1)$([char]6)sendkey shift 1500$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 2000`r$([char]1)$([char]6)sendkey ctrl 1500$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 2000`r$([char]1)$([char]6)sendkey delete$([char]6)bekle 300`r$([char]1)$([char]6)sendkey e$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey ctrl 1500$([char]6)$([char]6)mouse_move 0 -24$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 2000`r$([char]1)$([char]6)sendkey c$([char]6)bekle 500`r$([char]1)$([char]6)mouse_move 0 24$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)pencere ac`r$([char]1)bitti`r" }
    # Gezginde tarih ve siralama: RTC QEMU'da sabit bir ana kurulur (saat komutu, acilis satiri). Ev sahibi tarihli dosyalar koyar;
    # s siralamayi ad -> tarih -> boy dondurur, S ters cevirir (dizinler hep onde, esitlikte ad). Kopya cekirdegin RTC zamanini alir,
    # tasima eski tarihi korur; son disk ev sahibinde zaman alanlariyla denetlenir.
    @{ Ad = "gezgintarih"; Test = "";       Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\gezgintarih.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "tarih"; Fat32-DizinKoy $i "tarih" "alt"
                   Fat32-DosyaKoy $i "eski.txt" ([Text.Encoding]::ASCII.GetBytes("e")) "tarih" (Fat32-Zaman 2019 2 4 5 6 8)
                   Fat32-DosyaKoy $i "yeni.txt" ([Text.Encoding]::ASCII.GetBytes("yyy")) "tarih" (Fat32-Zaman 2024 12 31 23 58 0)
                   Fat32-DosyaKoy $i "orta.txt" ([Text.Encoding]::ASCII.GetBytes("o" * 20)) "tarih" (Fat32-Zaman 2022 7 15 12 30 0) (Fat32-Zaman 2001 1 1)
                   Fat32-DosyaKoy $i "tarihsiz.txt" ([Text.Encoding]::ASCII.GetBytes("ttttt")) "tarih" }
       QemuEk = @("-rtc", "base=2030-05-06T07:08:00", "-drive", "if=none,id=d0,format=raw,file=build/test/gezgintarih.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Saat      : 2030-05-06 07:0", "Saat sinamasi: ", "saat: 2030-05-06 07:0", "saat x`nkullanim: saat`n", "NOT:saat: yanit vermedi", "gezgin: /disk/tarih 5 girdi`ngezgin: sira tarih: alt -, tarihsiz.txt -, eski.txt 04.02.2019 05:06, orta.txt 15.07.2022 12:30, yeni.txt 31.12.2024 23:58`n", "gezgin: sira tarih ters: alt -, yeni.txt 31.12.2024 23:58, orta.txt 15.07.2022 12:30, eski.txt 04.02.2019 05:06, tarihsiz.txt -`n", "gezgin: sira boy ters: alt -, orta.txt 15.07.2022 12:30, tarihsiz.txt -, yeni.txt 31.12.2024 23:58, eski.txt 04.02.2019 05:06`n", "gezgin: sira boy: alt -, eski.txt 04.02.2019 05:06, yeni.txt 31.12.2024 23:58, tarihsiz.txt -, orta.txt 15.07.2022 12:30`n", "gezgin: sira ad: alt -, eski.txt 04.02.2019 05:06, orta.txt 15.07.2022 12:30, tarihsiz.txt -, yeni.txt 31.12.2024 23:58`n", "gezgin: panoda /disk/tarih/eski.txt`n", "gezgin: kopyalandi /disk/tarih/eski.txt -> /disk/tarih/alt/eski.txt 1 bayt`ngezgin: /disk/tarih/alt 1 girdi`n", "gezgin: kesildi /disk/tarih/orta.txt`n", "gezgin: tasindi /disk/tarih/orta.txt -> /disk/tarih/alt/orta.txt`ngezgin: /disk/tarih/alt 2 girdi`n", "gezgin: klasor olusturuldu /disk/tarih/alt/Yeni klas$([char]0xF6)r`ngezgin: /disk/tarih/alt 3 girdi`n", "gezgin: sira tarih: Yeni klas$([char]0xF6)r 06.05.2030 07:0", "orta.txt 15.07.2022 12:30, eski.txt 06.05.2030 07:0", "gezgin: cikildi`n", "gezgin +yaz +ekran: bitti, cikis 0`n", "gezgin: /veri ", "r.txt 06.05.2030 07:0", "gezgin +ekran: bitti, cikis 0`n", "seri satiri: bitti", "NOT:Panik", "NOT:RTC okunamadi")
       BekleSonra = {
           $i = Join-Path $kok "build\test\gezgintarih.img"
           $h = @(Fat32-Denetle $i); if ($h.Count) { "fsck: $($h -join '; ')" }
           $s1 = [regex]::Match($metin, "Saat      : 2030-05-06 07:(\d\d):(\d\d)"); $s2 = [regex]::Match($metin, "saat: 2030-05-06 07:(\d\d):(\d\d)")
           if (-not $s1.Success -or -not $s2.Success -or ([int]$s2.Groups[1].Value * 60 + [int]$s2.Groups[2].Value) -le ([int]$s1.Groups[1].Value * 60 + [int]$s1.Groups[2].Value)) { "saat acilistan sonra ilerlemedi" }
           $v = Fat32-Ac $i; $hh = @(); $t = (Fat32-Dizin $v $v.Kok ([ref]$hh)) | Where-Object { $_.Ad -ceq "tarih" } | Select-Object -First 1
           $a = (Fat32-Dizin $v $t.Ilk ([ref]$hh)) | Where-Object { $_.Ad -ceq "alt" } | Select-Object -First 1
           $ag = Fat32-Dizin $v $a.Ilk ([ref]$hh)
           $o = $ag | Where-Object { $_.Ad -ceq "orta.txt" } | Select-Object -First 1; if (-not $o -or $o.Zaman -ne (Fat32-Zaman 2022 7 15 12 30 0)) { "tasinan orta.txt tarihi korunmadi" }
           $e = $ag | Where-Object { $_.Ad -ceq "eski.txt" } | Select-Object -First 1; if (-not $e -or ($e.Zaman -shr 16) -ne ((Fat32-Zaman 2030 5 6) -shr 16)) { "kopya eski.txt RTC tarihini almadi" }
       }
       SeriGirdi = "saat`r$([char]1)saat x`r$([char]1)+yaz yaz /veri/r.txt merhaba`r$([char]1)calistir +ekran +yaz gezgin /disk/tarih`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey shift-s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey shift-s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey c$([char]6)bekle 400`r$([char]1)$([char]6)sendkey home$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 600`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey backspace$([char]6)bekle 600`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey x$([char]6)bekle 400`r$([char]1)$([char]6)sendkey up$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 600`r$([char]1)$([char]6)sendkey v$([char]6)bekle 800`r$([char]1)$([char]6)sendkey n$([char]6)bekle 400`r$([char]1)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)calistir +ekran gezgin /veri`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # AirBlade penceresi: root terminalde "airblade" yazinca +dinle +ekran +yaz ile pencereli acilir, ikinci cagri
    # pencereyi one alir. Pencerede R yeni kod uretir, F ozellik ister, Esc kapatir; root olmayana ret.
    @{ Ad = "airbladepencere"; Test = "";    Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 150
       Hazirla = { Fat32-Bicimle (Join-Path $kok "build\test\airbladepencere.img") 64 1 }
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-drive", "if=none,id=d0,format=raw,file=build/test/airbladepencere.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("airblade: root ister: once root yazin", "airblade: surec ", " basladi: +dinle +ekran +yaz`n", "airblade: yukleme acik, /disk/airblade`n", "airblade: 8443 dinleniyor`n", "airblade: pencere one alindi`n",
                 "kullanim: airblade (root", "pencere 3: AirBlade 100,100 652x462 surec ", "airblade: yardimci uygulama bagli degil`n", "airblade: bitti`n", "(airblade) kod elle yenilendi",
                 "seri satiri: bitti", "NOT:Panik", "NOT:pencere acilamadi", "NOT:zaten calisiyor")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $n = [regex]::Matches($seri, "airblade: esleme kodu \d{6}").Count; if ($n -ne 3) { "esleme kodu $n kez, 3 olmali" }
           $n = [regex]::Matches($seri, "airblade: bitti").Count; if ($n -ne 1) { "airblade bitti $n kez, 1 olmali" }
           $n = [regex]::Matches($seri, " basladi: \+dinle \+ekran \+yaz").Count; if ($n -ne 2) { "airblade $n kez basladi, 2 olmali" }
       }
       EkranPiksel = @(@(121, 136, 255, 45, 75), @(406, 390, 47, 41, 80), @(406, 518, 47, 41, 80), @(106, 124, 18, 18, 30), @(406, 391, 18, 18, 30))
       SeriGirdi = "airblade`r$([char]1)root`r$(if ($env:RAIDEN_ROOT_PAROLA) { $env:RAIDEN_ROOT_PAROLA } else { 'raiden' })`r$([char]1)airblade`r$([char]1)bekle 3000`r$([char]1)airblade`r$([char]1)airblade x`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)sendkey r$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey f$([char]6)bekle 1000`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 1500`r$([char]1)ps`r$([char]1)" +
                   "airblade`r$([char]1)bekle 3000`r$([char]1)pencere tasi 3 100 100`r$([char]1)bekle 1000`r$([char]1)pencere`r$([char]1)denetim`r$([char]1)bitti`r" }
    # Pencere dugmeleri: basliktaki kucult/buyut/kapat kutulari ve gorev cubugu. Gezgin boyutlanir acilir; buyutulunce
    # boyut olayini alip tum ekrana cizer, geri alininca eski yerine doner. Kalici terminal kucultulur ama buyutulmez.
    @{ Ad = "dugmeler";  Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Bekle = @("pencere 2: gezgin ", " 492x366 boyutlanir surec ", "pencere 2: gezgin 0,0 1280x", " boyutlanir buyuk surec ", "pencere 1: terminal 722,118 540x666 kalici gizli`n",
                 "pencere: 1 yok ya da boyutlanamaz", "pencere 2: gezgin 100,100 492x366 boyutlanir surec ", "pencere 2: gezgin 100,100 492x366 boyutlanir gizli surec ",
                 "seri satiri: bitti", "NOT:Panik", "NOT:gezgin: cikildi", "NOT:gezgin: pencere kapatildi")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $n = [regex]::Matches($seri, "pencere 2: gezgin 100,100 492x366 boyutlanir surec \d+ odak").Count; if ($n -ne 2) { "gezgin yerinde ve odakta $n kez, 2 olmali" }
           $n = [regex]::Matches($seri, "pencere 2: gezgin 0,0 1280x\d+ boyutlanir buyuk surec \d+ odak").Count; if ($n -ne 2) { "buyuk gezgin $n kez, 2 olmali" }
           $y = @([regex]::Matches($seri, "pencere 2: gezgin (\d+,\d+) 492x366 boyutlanir surec \d+ odak") | ForEach-Object { $_.Groups[1].Value })
           if ($y.Count -lt 2 -or $y[0] -ne $y[1] -or $y[0] -eq "0,0") { "geri alinan gezgin eski yerine donmedi: $($y -join ' ')" }
       }
       EkranPiksel = @(@(1206, 29, 48, 22, 28), @(1250, 8, 240, 230, 230), @(700, 29, 48, 22, 28))
       SeriGirdi = "calistir +ekran gezgin /`r$([char]1)bekle 1500`r$([char]1)pencere`r$([char]1)pencere buyut 2`r$([char]1)bekle 800`r$([char]1)" +
                   "$([char]6)mouse_move 613 -390$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 800`r$([char]1)pencere`r$([char]1)" +
                   "pencere kucult 1`r$([char]1)pencere buyut 1`r$([char]1)pencere one 1`r$([char]1)pencere tasi 2 100 100`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_move -703 100$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_move -350 680$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_move 365 -680$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 1000`r$([char]1)pencere`r$([char]1)" +
                   "$([char]6)mouse_move -200 300$([char]6)bekle 500`r$([char]1)bitti`r" }
    # RaidenIDE: gezginde kod dosyasina Enter belge_ac ile raidenide'yi acar; izinler acanla kesisir (yalniz +ekran ise salt okunur).
    # Kayit girinti, akilli geri silme, CRLF korunmasi, buyuk harfli uzanti ve yeni dosya; diske yazilanlar imajdan okunup denetlenir.
    @{ Ad = "raidenide"; Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 150
       Hazirla = { $i = Join-Path $kok "build\test\raidenide.img"; Fat32-Bicimle $i 128 2; Fat32-DizinKoy $i "" "kod"
                   Fat32-DosyaKoy $i "a.rai" ([Text.Encoding]::ASCII.GetBytes("fn topla(a, b):`n    return a + b`nprint(topla(2, 3))`n")) "kod"
                   Fat32-DizinKoy $i "" "c"; Fat32-DosyaKoy $i "b.CPP" ([Text.Encoding]::ASCII.GetBytes("int main()`r`n{`r`n}`r`n")) "c" }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/raidenide.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("gezgin: raidenide ile acildi /disk/kod/a.rai (surec ", "raidenide: /disk/kod/a.rai 52 bayt, 4 satir`n", "pencere 3: raidenide ", " 732x510 boyutlanir surec ",
                 "raidenide: kaydedildi /disk/kod/a.rai 72 bayt`n", "raidenide: cikildi`n", "raidenide +yaz +ekran: bitti, cikis 0`n",
                 "raidenide: /disk/kod/a.rai 72 bayt, 6 satir`n", "raidenide: kaydetme izni yok`n", "raidenide: kaydedilmemis degisiklik var, cikmak icin yine Esc`n", "raidenide: cikildi, kaydedilmemis degisiklik atildi`n", "raidenide +ekran: bitti, cikis 0`n",
                 "gezgin: raidenide ile acildi /disk/c/b.CPP (surec ", "raidenide: /disk/c/b.CPP 15 bayt, 4 satir, crlf`n", "raidenide: kaydedildi /disk/c/b.CPP 25 bayt`n",
                 "raidenide: /disk/yeni.py yeni dosya`n", "raidenide: kaydedildi /disk/yeni.py 1 bayt`n", "raidenide: calistirma: yalniz .rai dosyalari`n",
                 "raidenide: /disk/kod: bu bir dizin`n", "kullanim: raidenide [-d] <dosya>`n", "raidenide: pencere: izin yok`n",
                 "pencere 9: raidenide 40,40 732x510 boyutlanir surec ", "raidenide +ekran: calisiyor`n",
                 "seri satiri: bitti", "NOT:Panik", "NOT:raidenide: olay")
       BekleSonra = {
           $i = Join-Path $kok "build\test\raidenide.img"
           $a = Fat32-DosyaOku $i "kod/a.rai"; if ($null -eq $a -or [Text.Encoding]::ASCII.GetString($a) -cne "fn topla(a, b):`n    return a + b`nprint(topla(2, 3))`nfn f():`n    pass`nf()") { "kod/a.rai yanlis kaydedildi" }
           $b = Fat32-DosyaOku $i "c/b.CPP"; if ($null -eq $b -or [Text.Encoding]::ASCII.GetString($b) -cne "int main()`r`n{`r`n    r`r`n}`r`n") { "b.CPP crlf ya da girinti yanlis" }
           $y = Fat32-DosyaOku $i "yeni.py"; if ($null -eq $y -or [Text.Encoding]::ASCII.GetString($y) -cne "x") { "yeni.py yanlis" }
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           if ($seri -match "gezgin: /disk/kod/a.rai \d+ bayt") { "gezgin kod dosyasini onizledi" }
       }
       EkranPiksel = @(@(184, 116, 255, 96, 80), @(138, 140, 96, 200, 255), @(256, 140, 232, 200, 96), @(108, 90, 255, 64, 80), @(56, 364, 14, 14, 22),
                       @(446, 100, 28, 26, 42), @(446, 300, 18, 18, 30), @(300, 530, 26, 14, 22))
       SeriGirdi = "calistir +ekran +yaz gezgin /disk/kod`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 1500`r$([char]1)pencere`r$([char]1)$([char]6)sendkey ctrl-end$([char]6)$([char]6)sendkey f$([char]6)$([char]6)sendkey n$([char]6)$([char]6)sendkey spc$([char]6)$([char]6)sendkey f$([char]6)$([char]6)sendkey shift-8$([char]6)$([char]6)sendkey shift-9$([char]6)$([char]6)sendkey shift-slash$([char]6)$([char]6)sendkey ret$([char]6)$([char]6)sendkey p$([char]6)$([char]6)sendkey a$([char]6)$([char]6)sendkey s$([char]6)$([char]6)sendkey s$([char]6)$([char]6)sendkey ret$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey f$([char]6)$([char]6)sendkey shift-8$([char]6)$([char]6)sendkey shift-9$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-s$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)ps`r$([char]1)calistir +ekran gezgin /disk/kod`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 1500`r$([char]1)$([char]6)sendkey z$([char]6)$([char]6)sendkey ctrl-s$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 300`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)ps`r$([char]1)calistir +ekran +yaz gezgin /disk/c`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey ret$([char]6)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey end$([char]6)$([char]6)sendkey ret$([char]6)$([char]6)sendkey r$([char]6)$([char]6)sendkey ctrl-s$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)calistir +ekran +yaz raidenide /disk/yeni.py`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-a$([char]6)$([char]6)sendkey x$([char]6)$([char]6)sendkey ctrl-s$([char]6)$([char]6)sendkey ctrl-r$([char]6)bekle 800`r$([char]1)$([char]6)sendkey esc$([char]6)bekle 500`r$([char]1)calistir +ekran raidenide /disk/kod`r$([char]1)bekle 500`r$([char]1)calistir +ekran raidenide`r$([char]1)bekle 500`r$([char]1)calistir raidenide /disk/kod/a.rai`r$([char]1)bekle 800`r$([char]1)calistir +ekran raidenide /disk/kod/a.rai`r$([char]1)bekle 1500`r$([char]1)pencere`r$([char]1)pencere tasi 9 40 40`r$([char]1)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # RaidenIDE ipuclari: RaidenIDE'nin kural tabanli ipuclari (parantez yigini, baska dillerden kacan kaliplar, benzer ad onerisi).
    # Depodaki 58 gecerli .rai dosyasi yanlis alarm derlemidir, hepsi 0 ipucu vermeli; hatali ornek tam liste, Python yalniz parantez.
    @{ Ad = "raidenideipucu"; Test = "";     Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 240
       Hazirla = { $i = Join-Path $kok "build\test\raidenideipucu.img"; Fat32-Bicimle $i 128 2; foreach ($r in 1..4) { Fat32-DizinKoy $i "" "r$r" }
                   $d = @(Get-ChildItem (Join-Path $kok "user\rs") -Recurse -Filter *.rai | Sort-Object FullName)
                   for ($n = 0; $n -lt $d.Count; $n++) { Fat32-DosyaKoy $i ("{0:D2}.rai" -f ($n + 1)) ([IO.File]::ReadAllBytes($d[$n].FullName)) ("r" + ([Math]::Floor($n / 15) + 1)) }
                   Fat32-DosyaKoy $i "kotu.rai" ([Text.Encoding]::ASCII.GetBytes("fn topla(a, b):`n    return a + b`ndef kare(x):`n    return x * x`nlet y = 3;`nif (y > 2) {`n    prnt(topl(1, 2))`nelse if y:`n    pass`nwhile y > 0`n    y = y - 1)`nprint(topla(1, 2))`nok = True && false`nprivate w = 1`nwhile y {`nx = 2;`ns = `"([`" # ([`nz.prnt(1) || x`nz = [1, (2, 3]`nfn f(:`n"))
                   Fat32-DosyaKoy $i "a.py" ([Text.Encoding]::ASCII.GetBytes("def f(x):`n    print((x)`n"))
                   Fat32-DosyaKoy $i "c.rai" ([Text.Encoding]::ASCII.GetBytes("pirnt(1)`nok = not(y)`nx = print(1,`nlet y = 2`n")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/raidenideipucu.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("raidenide: /disk/kotu.rai 275 bayt, 21 satir`nraidenide: 17 ipucu`nraidenide: satir 3: fonksiyon anahtari fn: def/function yerine fn yaz`nraidenide: satir 5: degisken bildirimi yok: let/var/const kaldir`nraidenide: satir 6: kosul parantezi gerekmez, blok : ile acilir`nraidenide: satir 7: prnt tanimli degil; print mi?`nraidenide: satir 7: topl tanimli degil; topla mi?`nraidenide: satir 8: else if yerine elif`nraidenide: satir 10: satir sonunda : eksik`nraidenide: satir 11: fazladan ')'`nraidenide: satir 13: True yerine true`nraidenide: satir 13: && yerine and`nraidenide: satir 14: erisim belirteci ve donus tipi yok: fn ad(...):`nraidenide: satir 15: blok { ile degil : ile acilir`nraidenide: satir 16: satir sonunda ; gerekmez`nraidenide: satir 18: || yerine or`nraidenide: satir 19: '(' satir 19'de acildi, ']' ile kapaniyor`nraidenide: satir 19: kapanmamis '['`nraidenide: satir 20: kapanmamis '('`n", "raidenide: /disk/a.py 24 bayt, 3 satir`nraidenide: 1 ipucu`nraidenide: satir 2: kapanmamis '('`n",
                 "raidenide: ipucu satir 3`n", "raidenide: ipucu satir 5`n", "raidenide: kaydedildi /disk/kotu.rai 270 bayt`nraidenide: 16 ipucu`nraidenide: satir 3: fonksiyon anahtari fn: def/function yerine fn yaz`nraidenide: satir 6: kosul parantezi gerekmez, blok : ile acilir`nraidenide: satir 7: prnt tanimli degil; print mi?`nraidenide: satir 7: topl tanimli degil; topla mi?`nraidenide: satir 8: else if yerine elif`nraidenide: satir 10: satir sonunda : eksik`nraidenide: satir 11: fazladan ')'`nraidenide: satir 13: True yerine true`nraidenide: satir 13: && yerine and`nraidenide: satir 14: erisim belirteci ve donus tipi yok: fn ad(...):`nraidenide: satir 15: blok { ile degil : ile acilir`nraidenide: satir 16: satir sonunda ; gerekmez`nraidenide: satir 18: || yerine or`nraidenide: satir 19: '(' satir 19'de acildi, ']' ile kapaniyor`nraidenide: satir 19: kapanmamis '['`nraidenide: satir 20: kapanmamis '('`n",
                 "raidenide: /disk/c.rai 44 bayt, 5 satir`nraidenide: 2 ipucu`nraidenide: satir 1: pirnt tanimli degil; print mi?`nraidenide: satir 3: kapanmamis '('`n",
                 "pencere 2: raidenide 40,40 732x510 boyutlanir surec ", "seri satiri: bitti", "NOT:Panik", "NOT:raidenide: olay", "NOT:raidenide: pencere:", "NOT:raidenide: bellek yok")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $n = [regex]::Matches($seri, "raidenide: /disk/r\d/\d\d\.rai \d+ bayt, \d+ satir(, crlf)?\nraidenide: 0 ipucu\n").Count
           if ($n -ne 58) { "gecerli .rai derleminde $n dosya temiz, 58 olmali" }
           $i = Join-Path $kok "build\test\raidenideipucu.img"
           $b = Fat32-DosyaOku $i "kotu.rai"; if ($null -eq $b -or [Text.Encoding]::ASCII.GetString($b) -cnotmatch "(?m)^y = 3$") { "kotu.rai duzeltmesi kaydedilmedi" }
       }
       EkranPiksel = @(@(47, 146, 255, 176, 64), @(47, 194, 14, 14, 22), @(88, 140, 255, 176, 64), @(700, 500, 22, 18, 28), @(56, 500, 112, 112, 124))
       SeriGirdi = "calistir -o raidenide -d /disk/r1/01.rai`r$([char]1)calistir -o raidenide -d /disk/r1/02.rai`r$([char]1)calistir -o raidenide -d /disk/r1/03.rai`r$([char]1)calistir -o raidenide -d /disk/r1/04.rai`r$([char]1)calistir -o raidenide -d /disk/r1/05.rai`r$([char]1)calistir -o raidenide -d /disk/r1/06.rai`r$([char]1)calistir -o raidenide -d /disk/r1/07.rai`r$([char]1)calistir -o raidenide -d /disk/r1/08.rai`r$([char]1)calistir -o raidenide -d /disk/r1/09.rai`r$([char]1)calistir -o raidenide -d /disk/r1/10.rai`r$([char]1)calistir -o raidenide -d /disk/r1/11.rai`r$([char]1)calistir -o raidenide -d /disk/r1/12.rai`r$([char]1)calistir -o raidenide -d /disk/r1/13.rai`r$([char]1)calistir -o raidenide -d /disk/r1/14.rai`r$([char]1)calistir -o raidenide -d /disk/r1/15.rai`r$([char]1)calistir -o raidenide -d /disk/r2/16.rai`r$([char]1)calistir -o raidenide -d /disk/r2/17.rai`r$([char]1)calistir -o raidenide -d /disk/r2/18.rai`r$([char]1)calistir -o raidenide -d /disk/r2/19.rai`r$([char]1)calistir -o raidenide -d /disk/r2/20.rai`r$([char]1)calistir -o raidenide -d /disk/r2/21.rai`r$([char]1)calistir -o raidenide -d /disk/r2/22.rai`r$([char]1)calistir -o raidenide -d /disk/r2/23.rai`r$([char]1)calistir -o raidenide -d /disk/r2/24.rai`r$([char]1)calistir -o raidenide -d /disk/r2/25.rai`r$([char]1)calistir -o raidenide -d /disk/r2/26.rai`r$([char]1)calistir -o raidenide -d /disk/r2/27.rai`r$([char]1)calistir -o raidenide -d /disk/r2/28.rai`r$([char]1)calistir -o raidenide -d /disk/r2/29.rai`r$([char]1)calistir -o raidenide -d /disk/r2/30.rai`r$([char]1)calistir -o raidenide -d /disk/r3/31.rai`r$([char]1)calistir -o raidenide -d /disk/r3/32.rai`r$([char]1)calistir -o raidenide -d /disk/r3/33.rai`r$([char]1)calistir -o raidenide -d /disk/r3/34.rai`r$([char]1)calistir -o raidenide -d /disk/r3/35.rai`r$([char]1)calistir -o raidenide -d /disk/r3/36.rai`r$([char]1)calistir -o raidenide -d /disk/r3/37.rai`r$([char]1)calistir -o raidenide -d /disk/r3/38.rai`r$([char]1)calistir -o raidenide -d /disk/r3/39.rai`r$([char]1)calistir -o raidenide -d /disk/r3/40.rai`r$([char]1)calistir -o raidenide -d /disk/r3/41.rai`r$([char]1)calistir -o raidenide -d /disk/r3/42.rai`r$([char]1)calistir -o raidenide -d /disk/r3/43.rai`r$([char]1)calistir -o raidenide -d /disk/r3/44.rai`r$([char]1)calistir -o raidenide -d /disk/r3/45.rai`r$([char]1)calistir -o raidenide -d /disk/r4/46.rai`r$([char]1)calistir -o raidenide -d /disk/r4/47.rai`r$([char]1)calistir -o raidenide -d /disk/r4/48.rai`r$([char]1)calistir -o raidenide -d /disk/r4/49.rai`r$([char]1)calistir -o raidenide -d /disk/r4/50.rai`r$([char]1)calistir -o raidenide -d /disk/r4/51.rai`r$([char]1)calistir -o raidenide -d /disk/r4/52.rai`r$([char]1)calistir -o raidenide -d /disk/r4/53.rai`r$([char]1)calistir -o raidenide -d /disk/r4/54.rai`r$([char]1)calistir -o raidenide -d /disk/r4/55.rai`r$([char]1)calistir -o raidenide -d /disk/r4/56.rai`r$([char]1)calistir -o raidenide -d /disk/r4/57.rai`r$([char]1)calistir -o raidenide -d /disk/r4/58.rai`r$([char]1)calistir -o raidenide -d /disk/kotu.rai`r$([char]1)calistir -o raidenide -d /disk/a.py`r$([char]1)calistir -o raidenide -d /disk/c.rai`r$([char]1)calistir +ekran +yaz raidenide /disk/kotu.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-e$([char]6)bekle 300`r$([char]1)$([char]6)sendkey ctrl-e$([char]6)bekle 300`r$([char]1)$([char]6)sendkey delete$([char]6)$([char]6)sendkey delete$([char]6)$([char]6)sendkey delete$([char]6)$([char]6)sendkey delete$([char]6)$([char]6)sendkey end$([char]6)$([char]6)sendkey backspace$([char]6)$([char]6)sendkey ctrl-s$([char]6)bekle 800`r$([char]1)pencere`r$([char]1)pencere tasi 2 40 40`r$([char]1)bekle 800`r$([char]1)bitti`r" }
    # RaidenIDE calistirma: Ctrl+R .rai dosyasini kaydedip rs ile calistirir, cikti alt panele ve seriye akar; Esc durdurur,
    # pencere kapaninca cocuk surec de olur. cok.rai 4 KB'lik halkayi asar: geri basincla tek satir kaybolmamali.
    # tikali.rai halkayi doldurur: cocuk yaz icinde beklerken pencere kapanirsa da olmeli. Ikinci Ctrl+R cekirdegin tek cocuk sinirina takilir.
    # ekran_sinama cocuk baska surecin cocuguna dokunamamali, kendi cocugunun ciktisini \r dahil almali, toplanan cocugu bir daha okuyamamali.
    # rs -h hata ayiklayici: ilk deyimde durur; adim, ustunden, cik, kesme noktasi, degiskenler (yereli golgeleyen kuresel
    # gizlenir; ic kapsam once), bos satir son komutu yineler. Ayni satirdaki ic deyimde ikinci kez durmaz; prelude (Error.init) adimlanmaz;
    # -k ile ilk durak kesme noktasidir, gecersiz ve yinelenen satirlar atilir; b 9 ile cikar, Ctrl+D kesmesiz surdurur.
    @{ Ad = "hd"; Test = ""; Bellek = "512M"; Sure = 300
       Hazirla = { $i = Join-Path $kok "build\test\hd.img"; Fat32-Bicimle $i 128 2
                   Fat32-DosyaKoy $i "hd.rai" ([Text.Encoding]::ASCII.GetBytes("fn kare(n):`n    k = n * n`n    return k`n`nfn topla(liste):`n    t = 0`n    for x in liste:`n        t = t + kare(x)`n    return t`n`nn = `"hd`"`nsonuc = topla([1, 2, 3])`nif sonuc > 10: print(`"buyuk`")`nprint(f`"sonuc {sonuc}`")`n"))
                   Fat32-DosyaKoy $i "hata.rai" ([Text.Encoding]::ASCII.GetBytes("try:`n    throw Error(`"ozel`")`ncatch e:`n    print(e.message)`nx = [1]`nprint(x[5])`n")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/hd.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @((@('raiden> rs -h /disk/hd.rai', 'hd: satir 11 derinlik 0: n = "hd"', 'hd> g', 'hd: kuresel: kare = <fn kare>, topla = <fn topla>', 'hd> a', 'hd: satir 12 derinlik 0: sonuc = topla([1, 2, 3])',
                   'hd> a', 'hd: satir 6 derinlik 1: t = 0', 'hd> ', 'hd: satir 7 derinlik 1: for x in liste:', 'hd> u', 'hd: satir 8 derinlik 1: t = t + kare(x)', 'hd> g',
                   'hd: yerel: x = 1, liste = [1, 2, 3], t = 0', 'hd: kuresel: kare = <fn kare>, n = "hd", topla = <fn topla>', 'hd> k 3', 'hd: kesme noktasi 3', 'hd> l', 'hd: kesme noktalari: 3',
                   'hd> d', 'hd: satir 3 derinlik 2: return k', 'hd> g n', 'hd: n = 1', 'hd> g k', 'hd: k = 1', 'hd> g', 'hd: yerel: k = 1, n = 1', 'hd: kuresel: kare = <fn kare>, topla = <fn topla>', 'hd> c', 'hd: satir 8 derinlik 1: t = t + kare(x)', 'hd> c', 'hd: satir 3 derinlik 2: return k',
                   'hd> s 3', 'hd: kesme noktasi 3 silindi', 'hd> s 3', 'hd: 3. satirda kesme noktasi yok', 'hd> k 99', 'hd: satir 1-15 arasinda olmali', 'hd> x',
                   'hd: komutlar: a adim, u ustunden, c cik, d devam, k N / s N kesme noktasi, l liste, g [ad] degiskenler, b bitir', 'hd> g n', 'hd: n = 2', 'hd> g yok', "hd: 'yok' tanimli degil",
                   'hd> d', 'buyuk', 'sonuc 14', 'hd: program bitti', 'raiden> ') -join "`n"),
                 (@('raiden> rs -h /disk/hata.rai', 'hd: satir 1 derinlik 0: try:', 'hd> a', 'hd: satir 2 derinlik 0: throw Error("ozel")', 'hd> a', 'hd: satir 4 derinlik 0: print(e.message)', 'hd> u', 'ozel',
                   'hd: satir 5 derinlik 0: x = [1]', 'hd> d', 'hd: program hatayla bitti', 'hata: ') -join "`n"),
                 (@('raiden> rs -h -k 6 /disk/hata.rai', 'ozel', 'hd: satir 6 derinlik 0: print(x[5])', 'hd> g x', 'hd: x = [1]', 'hd> d', 'hd: program hatayla bitti', 'hata: ') -join "`n"),
                 (@('raiden> rs -h /disk/hd.rai', 'hd: satir 11 derinlik 0: n = "hd"', 'hd> k 13', 'hd: kesme noktasi 13', 'hd> d', 'hd: satir 13 derinlik 0: if sonuc > 10: print("buyuk")', 'hd> a', 'buyuk',
                   'hd: satir 14 derinlik 0: print(f"sonuc {sonuc}")', 'hd> b', 'hd: program durduruldu', 'raiden> rs -h /disk/hd.rai', 'hd: satir 11 derinlik 0: n = "hd"', 'hd> ',
                   'hd: girdi bitti, program durmadan suruyor', 'buyuk', 'sonuc 14', 'hd: program bitti', 'raiden> rs -h', 'kullanim: rs -h [-k satir,satir...] dosya.rai [arg...]', 'raiden> rs -h -k 3,-1 /disk/hd.rai',
                   'rs: -k satir listesi gecersiz: 3,-1', 'raiden> rs -h -k 40,9,2,40 /disk/hd.rai', 'hd: 40. satir yok, kesme noktasi atlandi', 'hd: satir 2 derinlik 2: k = n * n', 'hd> c', 'hd: satir 8 derinlik 1: t = t + kare(x)', 'hd> l', 'hd: kesme noktalari: 2 9',
                   'hd> k 1', 'hd: kesme noktasi 1', 'hd> l', 'hd: kesme noktalari: 1 2 9', 'hd> s 2', 'hd: kesme noktasi 2 silindi', 'hd> s 9', 'hd: kesme noktasi 9 silindi', 'hd> d', 'buyuk', 'sonuc 14',
                   'hd: program bitti', 'raiden> ') -join "`n"),
                 "rs: bitti, cikis 1", "rs: bitti, cikis 9", "rs: bitti, cikis 2", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:", "NOT:self.message", "NOT:derinlik 1: self")
       SeriGirdi = "rs -h /disk/hd.rai`r" + ((@("g", "a", "a", "", "u", "g", "k 3", "l", "d", "g n", "g k", "g", "c", "c", "s 3", "s 3", "k 99", "x", "g n", "g yok", "d") | ForEach-Object { "$([char]2)$_`r" }) -join "") +
                   "$([char]1)rs -h /disk/hata.rai`r$([char]2)a`r$([char]2)a`r$([char]2)u`r$([char]2)d`r" +
                   "$([char]1)rs -h -k 6 /disk/hata.rai`r$([char]2)g x`r$([char]2)d`r$([char]1)rs -h /disk/hd.rai`r$([char]2)k 13`r$([char]2)d`r$([char]2)a`r$([char]2)b`r" +
                   "$([char]1)rs -h /disk/hd.rai`r$([char]2)$([char]4)$([char]1)rs -h`r$([char]1)rs -h -k 3,-1 /disk/hd.rai`r$([char]1)rs -h -k 40,9,2,40 /disk/hd.rai`r" +
                   ((@("c", "l", "k 1", "l", "s 2", "s 9", "d") | ForEach-Object { "$([char]2)$_`r" }) -join "") + "$([char]1)ps`rbitti`r" }
    # RaidenIDE hata ayiklama: F9 imlecin satirina kesme noktasi koyar / kaldirir (calisirken rs'e k / s gider), F5 baslatir
    # ya da surdurur, F10 ustunden, F11 adim, Shift+F11 cik; her durakta satir vurgulanir, degiskenler (g) ipucu cubuguna yazilir.
    # hd> istemi ve hd: satirlari cikti paneline girmez. Cagri satirinda F10 iceri girmez; surdurulen program uyurken durak
    # isareti silinmis olmali (ara1). Ikinci oturum F10 ile ilk deyimde durur (ara2), durakta Esc ile durdurulunca isaret kalkar.
    @{ Ad = "raidenidehd"; Test = ""; Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 240
       Hazirla = { $i = Join-Path $kok "build\test\raidenidehd.img"; Fat32-Bicimle $i 128 2
                   Fat32-DosyaKoy $i "hd.rai" ([Text.Encoding]::ASCII.GetBytes("fn kare(n):`n    k = n * n`n    return k`n`nt = 0`nfor i in range(3):`n    t = t + kare(i)`nprint(f`"t {t}`")`ninclude sys`nsys.uyu(4000)`n")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/raidenidehd.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("raidenide: kesme noktasi: satir 3`n", (@("raidenide: hata ayiklaniyor /disk/hd.rai", "raidenide: hata ayiklayici: kesme noktasi 3", "raidenide: hata ayiklayici: satir 3 durdu", "raidenide: hata ayiklayici: yerel k = 0, n = 0", "raidenide: hata ayiklayici: kuresel kare = <fn kare>, t = 0", "raidenide: kesme noktasi silindi: satir 3", "raidenide: hata ayiklayici: kesme noktasi 3 silindi", "raidenide: hata ayiklayici: satir 7 durdu", "raidenide: hata ayiklayici: yerel i = 1", "raidenide: hata ayiklayici: kuresel kare = <fn kare>, t = 0") -join "`n"),
                 (@("raidenide: hata ayiklayici: satir 7 durdu", "raidenide: hata ayiklayici: yerel i = 2", "raidenide: hata ayiklayici: kuresel kare = <fn kare>, t = 1", "raidenide: hata ayiklayici: satir 2 durdu", "raidenide: hata ayiklayici: yerel n = 2", "raidenide: hata ayiklayici: kuresel kare = <fn kare>, t = 1", "raidenide: hata ayiklayici: satir 8 durdu", "raidenide: hata ayiklayici: kuresel kare = <fn kare>, t = 5", "raidenide: > t 5", "raidenide: hata ayiklayici: program bitti", "raidenide: calistirma bitti, cikis 0") -join "`n"),
                 (@("raidenide: hata ayiklaniyor /disk/hd.rai", "raidenide: hata ayiklayici: satir 5 durdu", "raidenide: hata ayiklayici: kuresel kare = <fn kare>", "raidenide: kesme noktasi: satir 3", "raidenide: hata ayiklayici: kesme noktasi 3", "raidenide: calistirma durduruldu") -join "`n"),
                 "seri satiri: bitti", "NOT:Panik", "NOT:raidenide: olay", "NOT:komut gonderilemedi", "NOT:raidenide: > hd", "NOT:satir 1 durdu", "NOT:satir 5 durdu`nraidenide: hata ayiklayici: kesme")
       EkranPiksel = @(@(800, 400, 18, 18, 30, "ara1"), @(362, 396, 14, 14, 22, "ara1"),
                       @(318, 276, 224, 48, 64, "ara2"), @(800, 330, 58, 50, 24, "ara2"), @(362, 324, 255, 208, 64, "ara2"), @(800, 276, 28, 26, 42, "ara2"), @(800, 300, 18, 18, 30, "ara2"),
                       @(318, 276, 224, 48, 64), @(800, 330, 18, 18, 30), @(362, 324, 14, 14, 22), @(800, 300, 18, 18, 30))
       SeriGirdi = "calistir +ekran raidenide /disk/hd.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey down$([char]6)$([char]6)sendkey down$([char]6)$([char]6)sendkey f9$([char]6)$([char]2)$([char]6)sendkey f5$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey f9$([char]6)$([char]7)raidenide: hata ayiklayici: kesme noktasi 3 silindi$([char]7)$([char]6)sendkey f10$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey f10$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey f11$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey shift-f11$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey f5$([char]6)$([char]7)raidenide: > t 5$([char]7)$([char]6)screendump build/test/ekran-ara1.png -f png$([char]6)$([char]7)raidenide: calistirma bitti, cikis 0$([char]7)$([char]6)sendkey f10$([char]6)$([char]7)raidenide: hata ayiklayici: kuresel$([char]7)$([char]6)sendkey f9$([char]6)$([char]7)raidenide: hata ayiklayici: kesme noktasi 3$([char]7)$([char]6)screendump build/test/ekran-ara2.png -f png$([char]6)$([char]6)sendkey esc$([char]6)$([char]7)raidenide: calistirma durduruldu$([char]7)$([char]2)bitti`r" }
    @{ Ad = "raidenidecalistir"; Test = ""; Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 240
       Hazirla = { $i = Join-Path $kok "build\test\raidenidecalistir.img"; Fat32-Bicimle $i 128 2
                   Fat32-DosyaKoy $i "p.rai" ([Text.Encoding]::ASCII.GetBytes("include sys`nprint(`"mer\rhaba`")`nfor i in range(3):`n    print(i * 2)`nsys.cik(3)`n"))
                   Fat32-DosyaKoy $i "sonsuz.rai" ([Text.Encoding]::ASCII.GetBytes("while true:`n    print(`"x`")`n"))
                   Fat32-DosyaKoy $i "tikali.rai" ([Text.Encoding]::ASCII.GetBytes("include sys`ns = `"x`"`nfor i in range(12):`n    s = s + s`nwhile true:`n    sys.yaz(s)`n"))
                   Fat32-DosyaKoy $i "cok.rai" ([Text.Encoding]::ASCII.GetBytes("for i in range(1500):`n    print(i)`n"))
                   Fat32-DosyaKoy $i "x.rai" ([Text.Encoding]::ASCII.GetBytes("include sys`nprint(`"a`")`nprint(`"[`" + sys.yetenek() + `"]`")`nsys.yaz(`"b`")`n")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/raidenidecalistir.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("raidenide: calistiriliyor /disk/p.rai`nraidenide: > merhaba`nraidenide: > 0`nraidenide: > 2`nraidenide: > 4`nraidenide: calistirma bitti, cikis 3`n",
                 "raidenide: calistirma: kaydedilmemis degisiklik, yazma izni yok`n", "raidenide: cikildi, kaydedilmemis degisiklik atildi`n",
                 "raidenide: calistiriliyor /disk/sonsuz.rai`n", "raidenide: calistirilamadi: mesgul`n", "raidenide: calistirma durduruldu`n",
                 "raidenide: calistiriliyor /disk/tikali.rai`n", "ekran_sinama: cocuk dogru`n", "rs (sinanan) (toplanacak): calisiyor`n", "ekran_sinama +ekran: bitti, cikis 0`n", "raidenide: pencere kapatildi`n",
                 "raidenide: calistiriliyor /disk/cok.rai`n", "raidenide: > 1499`nraidenide: calistirma bitti, cikis 0`n",
                 "raidenide: /disk/yok/y.rai yeni dosya`n",
                 "raidenide: kaydedildi /disk/x.rai 70 bayt`nraidenide: calistiriliyor /disk/x.rai`nraidenide: > a`nraidenide: > []`nraidenide: > b`nraidenide: calistirma bitti, cikis 0`n",
                 "pencere 7: raidenide 40,40 732x510 boyutlanir surec ", "seri satiri: bitti", "NOT:Panik", "NOT:raidenide: olay",
                 "NOT:rs (sinanan): calisiyor", "NOT:rs (sinanan): oluyor", "NOT:calistiriliyor /disk/yok/y.rai", "NOT:raidenide: calistirilamadi: dosya yok")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $b = $seri.IndexOf("raidenide: calistiriliyor /disk/cok.rai")
           $s = if ($b -ge 0) { @([regex]::Matches($seri.Substring($b), "(?m)^raidenide: > (\d+)$") | ForEach-Object { [int]$_.Groups[1].Value }) } else { @() }
           $dogru = $s.Count -eq 1500; for ($n = 0; $dogru -and $n -lt 1500; $n++) { if ($s[$n] -ne $n) { $dogru = $false } }
           if (-not $dogru) { "cok.rai ciktisi eksik ya da sirasiz: $($s.Count) satir" }
           $n = [regex]::Matches($seri, [regex]::Escape("(toplanacak)")).Count; if ($n -ne 1) { "(toplanacak) $n kez goruldu, yalniz calisan cocukta 1 kez olmali" }
           $n = [regex]::Matches($seri, "raidenide: calistiriliyor /disk/x.rai").Count; if ($n -ne 2) { "x.rai $n kez calisti, 2 olmali" }
           $x = Fat32-DosyaOku (Join-Path $kok "build\test\raidenidecalistir.img") "x.rai"
           if ($null -eq $x -or [Text.Encoding]::ASCII.GetString($x) -cne "include sys`nprint(`"a`")`nprint(`"[`" + sys.yetenek() + `"]`")`nsys.yaz(`"b`")`n ") { "x.rai calistirmadan once kaydedilmedi" }
       }
       EkranPiksel = @(@(640, 330, 22, 42, 34), @(54, 332, 96, 216, 144), @(54, 360, 240, 230, 230), @(440, 440, 12, 20, 16), @(440, 300, 18, 18, 30))
       SeriGirdi = "calistir +ekran raidenide /disk/p.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: calistirma bitti, cikis 3$([char]7)$([char]6)sendkey x$([char]6)$([char]6)sendkey ctrl-r$([char]6)$([char]2)$([char]6)sendkey esc$([char]6)$([char]6)sendkey esc$([char]6)$([char]6)sendkey esc$([char]6)$([char]2)calistir +ekran raidenide /disk/sonsuz.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: > x$([char]7)$([char]6)sendkey ctrl-r$([char]6)$([char]2)$([char]6)sendkey esc$([char]6)$([char]7)raidenide: calistirma durduruldu$([char]7)$([char]6)sendkey esc$([char]6)$([char]6)sendkey esc$([char]6)$([char]2)calistir +ekran raidenide /disk/tikali.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: calistiriliyor /disk/tikali.rai$([char]7)$([char]2)calistir +ekran ekran_sinama cocuk`r$([char]1)bekle 2000`r$([char]1)ps`r$([char]1)pencere kapat 4`r$([char]1)bekle 1000`r$([char]1)ps`r$([char]1)calistir +ekran raidenide /disk/cok.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: calistirma bitti, cikis 0$([char]7)$([char]6)sendkey esc$([char]6)$([char]6)sendkey esc$([char]6)$([char]2)calistir +ekran +yaz raidenide /disk/yok/y.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-r$([char]6)$([char]2)$([char]6)sendkey esc$([char]6)$([char]2)calistir +ekran +yaz raidenide /disk/x.rai`r$([char]1)bekle 1500`r$([char]1)$([char]6)sendkey ctrl-end$([char]6)$([char]6)sendkey spc$([char]6)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: calistirma bitti, cikis 0$([char]7)$([char]6)sendkey esc$([char]6)$([char]6)sendkey ctrl-r$([char]6)$([char]7)raidenide: calistirma bitti, cikis 0$([char]7)pencere tasi 7 40 40`r$([char]1)bekle 800`r$([char]1)bitti`r" }
    # Masaustu simgesi: ilk tik secer, ikinci tik gezgini acar (root degilse yalniz ekran izni, root ise yazma da);
    # gezgin aciksa simge yenisini acmaz, var olani one alir. Son ekranda secili simgenin pikselleri denetlenir.
    @{ Ad = "masaustu";  Test = "";          Bellek = "512M"; Cozunurluk = "1280x800"; Sure = 120
       Hazirla = { $i = Join-Path $kok "build\test\masaustu.img"; Fat32-Bicimle $i 64 1; Fat32-DosyaKoy $i "sil.txt" ([Text.Encoding]::ASCII.GetBytes("silinecek")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/masaustu.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Pencere   : birlestirici acik, 40x25 karo, gorev cubugu, gezgin simgesi`n", "basladi: gezgin +ekran`n", "gezgin: / 5 girdi`n", "gezgin: sil.txt: izin yok`n", "masaustu: gezgin one alindi`n",
                 "gezgin: cikildi`n", "gezgin +ekran: bitti, cikis 0`n", "basladi: gezgin +ekran +yaz`n", "gezgin: /disk 3 girdi`n", "gezgin: silindi /disk/sil.txt`n", "gezgin +yaz +ekran: bitti, cikis 0`n",
                 "seri satiri: bitti", "NOT:Panik", "NOT:masaustu: gezgin acilamadi", "NOT:zaten aciliyor")
       BekleSonra = {
           if ($null -ne (Fat32-DosyaOku (Join-Path $kok "build\test\masaustu.img") "sil.txt")) { "sil.txt silinmedi" }
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $n = [regex]::Matches($seri, 'masaustu: ').Count; if ($n -ne 3) { "masaustu satiri $n kez" }
       }
       EkranPiksel = @(@(64, 142, 48, 22, 28), @(119, 189, 48, 22, 28), @(78, 146, 230, 30, 42), @(76, 150, 230, 30, 42), @(78, 152, 90, 26, 32), @(70, 176, 240, 230, 230), @(63, 142, 10, 10, 18), @(120, 166, 10, 10, 18), @(64, 190, 10, 10, 18))
       SeriGirdi = "bekle 500`r$([char]1)$([char]6)mouse_move -548 -234$([char]6)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 300`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 1500`r$([char]1)" +
                   "$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 500`r$([char]1)pencere`r$([char]1)pencere one 1`r$([char]1)pencere tasi 2 640 20`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 500`r$([char]1)" +
                   "$([char]6)sendkey esc$([char]6)bekle 800`r$([char]1)ps`r$([char]1)root`r$(if ($env:RAIDEN_ROOT_PAROLA) { $env:RAIDEN_ROOT_PAROLA } else { 'raiden' })`r$([char]1)$([char]6)mouse_button 1$([char]6)$([char]6)mouse_button 0$([char]6)bekle 1500`r$([char]1)" +
                   "$([char]6)sendkey end$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey up$([char]6)$([char]6)sendkey ret$([char]6)bekle 800`r$([char]1)$([char]6)sendkey end$([char]6)$([char]6)sendkey delete$([char]6)$([char]6)sendkey e$([char]6)bekle 800`r$([char]1)" +
                   "pencere`r$([char]1)$([char]6)sendkey esc$([char]6)$([char]6)mouse_move 300 0$([char]6)bekle 800`r$([char]1)ps`r$([char]1)bitti`r" }
    # Disk buyutme (run.ps1 -Disk): 64 MiB'lik dolu imaj yerinde 128 MiB'a buyutulur; eski dosyalar okunur,
    # eski diske sigmayacak 4 MiB'lik dosya yazilir, imaj sonra ev sahibinde denetlenir.
    @{ Ad = "diskbuyut"; Test = "";          Bellek = "512M"; Sure = 240
       Hazirla = {
           $i = Join-Path $kok "build\test\diskbuyut.img"
           Fat32-Bicimle $i 64 1
           $d = New-Object byte[] (60MB); (New-Object Random 3).NextBytes($d)
           Fat32-DosyaKoy $i "dolgu.bin" $d
           Fat32-DizinKoy $i "" "belgeler"; Fat32-DosyaKoy $i "not.txt" ([Text.Encoding]::ASCII.GetBytes("buyumeden once")) "belgeler"
           Fat32-DizinKoy $i "" "betik"
           Fat32-DosyaKoy $i "doldur.rai" ([Text.Encoding]::ASCII.GetBytes("include fs`ns = `"0123456789abcdef`"`ni = 0`nwhile i < 18:`n    s = s + s`n    i = i + 1`nfs.yaz(`"/disk/yeni.bin`", s)`nprint(`"yazildi `" + str(fs.boy(`"/disk/yeni.bin`")))`n")) "betik"
           Fat32-Buyut $i 128
       }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/diskbuyut.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : virtio-blk, 262144 sektor (128 MiB)", "Disk      : FAT32, /disk baglandi", "buyumeden once", "yazildi 4194304", "seri satiri: bitti", "NOT:Panik", "NOT:hata", "NOT:Sayfa hatasi")
       BekleSonra = {
           $i = Join-Path $kok "build\test\diskbuyut.img"
           foreach ($h in @(Fat32-Denetle $i)) { "denetim: $h" }
           $y = Fat32-DosyaOku $i "/yeni.bin"
           if ($null -eq $y -or $y.Length -ne 4MB -or [Text.Encoding]::ASCII.GetString($y, 4MB - 16, 16) -ne "0123456789abcdef") { "yeni.bin ev sahibinde okunamadi" }
           $d = Fat32-DosyaOku $i "/dolgu.bin"
           $o = New-Object byte[] (60MB); (New-Object Random 3).NextBytes($o)
           if ($null -eq $d -or -not [Linq.Enumerable]::SequenceEqual([byte[]]$d, $o)) { "dolgu.bin bozuldu" }
       }
       SeriGirdi = "cat /disk/belgeler/not.txt`r$([char]1)rs +yaz /disk/betik/doldur.rai`r$([char]1)ls /disk`r$([char]1)bitti`r" }
    @{ Ad = "dinle";     Test = "";          Bellek = "512M"; Sure = 120; Istemci = 18090
       QemuEk = @("-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18090-:8080", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("tcp oz sinama: 21 durum dogru", "dinle_sinama: izin yok dogru", "dinle_sinama: bitti, cikis 0", "dinle_sinama: 8080 dinleniyor",
                 "dinle_sinama: baglanti 10.0.2.2:", "dinle_sinama: alindi MERHABA-1`ndinle_sinama: ikinci DOGRU:RAIDEN-SUNUCU:MERHABA-1`n",
                 "dinle_sinama: alindi MERHABA-2`ndinle_sinama: ikinci DOGRU:RAIDEN-SUNUCU:MERHABA-2`ndinle_sinama: bitti`n", "dinle_sinama +dinle: bitti, cikis 0",
                 "dinle_sinama: bekliyor", "dinle_sinama +dinle: calisiyor", "(dinle_sinama): sonlandirildi", "dinle_sinama: port yeniden acildi", "seri satiri: bitti", "NOT:Panik")
       SeriGirdi = "calistir dinle_sinama yok`rbekle 1500`rcalistir +dinle dinle_sinama sun`rbekle 20000`rcalistir +dinle dinle_sinama bekle`rbekle 1500`rps`r" +
                   "oldur dinle_sinama`rbekle 1000`rcalistir +dinle dinle_sinama tekrar`rbekle 1500`rbitti`r" }
    # Uygulama denetim kaydi: +dinle ister; bos/uzun/denetim karakterli metin ve cekirdek adresi reddedilir (jeton harcamaz).
    # Jeton kovasi 16 olay, 250 ms'de bir dolar, 16'yi asmaz; asan cagri MESGUL ve tek "uygulama-sinir" satirinda birlesir.
    # Disk satirinda UTF-8 korunur, % ve | kacar, 48 bayttan uzun metin kesik isaretlenir.
    @{ Ad = "denetimekle"; Test = "";      Bellek = "512M"; Sure = 120
       Hazirla = { Fat32-Bicimle (Join-Path $kok "build\test\denetimekle.img") 64 1 }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/denetimekle.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("dinle_sinama: izin yok dogru", "dinle_sinama: kayit dogru", "dinle_sinama +dinle: bitti, cikis 0", "seri satiri: bitti", "NOT:Panik")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $i = $seri.IndexOf("raiden# denetim`n")
           if ($i -lt 0) { "denetim listesi yok"; return }
           $gelen = @(foreach ($m in [regex]::Matches($seri.Substring($i), '(?m)^#\d+ \d+\.\d{3} s (uygulama.+)$')) { $m.Groups[1].Value -replace 'surec [1-9]\d*', 'surec N' -replace 'son \d+\.\d{3} s', 'son T' })
           $beklenen = @("uygulama surec N (dinle_sinama) patlama x16, son T", "uygulama-sinir surec N (dinle_sinama) olay atlandi x2, son T",
                         "uygulama surec N (dinle_sinama) dolum", "uygulama-sinir surec N (dinle_sinama) olay atlandi", "uygulama surec N (dinle_sinama) kesir",
                         "uygulama surec N (dinle_sinama) $('u' * 48)...", "uygulama surec N (dinle_sinama) turkce ?????? % | x15, son T",
                         "uygulama-sinir surec N (dinle_sinama) olay atlandi")
           if (($gelen -join "|") -cne ($beklenen -join "|")) { "denetim: beklenen [$($beklenen -join ' / ')] gelen [$($gelen -join ' / ')]" }
           $c = Fat32-DosyaOku (Join-Path $kok "build\test\denetimekle.img") "/denetim.kayit"
           $t = if ($c) { [Text.Encoding]::UTF8.GetString($c) } else { "" }
           if ($t -cnotmatch "\|uygulama\|\d+\|\d+\|15\|\d+\|dinle_sinama\|0\|0\|0\|turkce $([char]0x11F)$([char]0xFC)$([char]0x15F) %25 %7C\|[0-9a-f]{64}`n") { "disk satiri: turkce metin yanlis" }
           if ($t -cnotmatch "\|uygulama\|\d+\|\d+\|1\|\d+\|dinle_sinama\|0\|0\|1\|$('u' * 48)\|[0-9a-f]{64}`n") { "disk satiri: kesik metin yanlis" }
           if ($t -cnotmatch "\|uygulama-sinir\|\d+\|\d+\|2\|\d+\|dinle_sinama\|0\|0\|0\|\|[0-9a-f]{64}`n") { "disk satiri: sinir yanlis" }
           if ($t -cmatch "\|uygulama\|[^`n]*\|(son|x|a)\|") { "reddedilen metin kayda girdi" }
       }
       SeriGirdi = "calistir dinle_sinama yok`rbekle 1500`rcalistir +dinle dinle_sinama kayit`rbekle 9000`rps`rdenetim`rbekle 2500`rbitti`r" }
    @{ Ad = "kripto";    Test = "";          Bellek = "512M"; Sure = 120
       Bekle = @("kripto_sinama: 104 durum dogru", "kripto_sinama: x25519 1000 tur ", "kripto_sinama: p256 imza ", "kripto_sinama: bitti, cikis 0", "seri satiri: bitti", "NOT:HATA", "NOT:Panik")
       SeriGirdi = "calistir kripto_sinama`rbekle 8000`rps`rbitti`r" }
    # Kart koprusu (COM2): tools/sahte-kart.py QEMU'nun ikinci seri portuna baglanip ESP32 gibi cevap verir.
    # Izin, kullanim, sor / yaz / dinle, UTF-8, kesik satir, 300 satirlik akis, sahipsizken tasma ve ikinci sahip.
    @{ Ad = "kart";      Test = "";          Bellek = "512M"; Sure = 180; SahteKart = $true
       QemuEk = @("-chardev", "socket,id=kart0,host=127.0.0.1,port=$kart_port,server=on,wait=off", "-serial", "chardev:kart0")
       Bekle = @("Kart      : COM2 115200 8N1, IRQ3 -> vektor ", "kart oz sinama: halka 4095 bayt tutar", "kart: izin yok; calistir +kart kart ... ile baslatin", "kart +ag: bitti, cikis 3", "kullanim: kart sor <metin> | yaz <metin> | dinle [ms [metin]] | sohbet", "kart +kart: bitti, cikis 2", "kart: pong", "kart: ESP32-sahte v1 240MHz", "kart: led=1", "kart: yanki: $([char]0x011F)$([char]0x00FC)$([char]0x015F)$([char]0x0130)$([char]0x0131) merhaba", "kart: cevap gelmedi", "kart: uuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuu [kesik]", "< deger 0`n", "< deger 299`nkart: 3190 bayt, 300 satir, tasan 0`n", "kart: 9 bayt gonderildi", "kart: 6 bayt gonderildi", "kart: COM2 IRQ3, alinan 0, gonderilen 0, halkada 0, tasan 0, donanim tasmasi 0, bos`n", "kart`nkart: COM2 IRQ3, alinan 7750, gonderilen 72, halkada 4095, tasan 1906, donanim tasmasi 0, bos`n", "kart sor ping`nkart: izin yok; calistir +kart kart ... ile baslatin`n", "kart: baska bir surec kullaniyor", "kart_sinama: bos 12 durum dogru", "kart_sinama: mesgul 4 durum dogru", "kart: sohbet; yazilan satir karta gider, .cik ile cikilir", "< pong", "< ? selam", "kart: sohbet bitti", "kart: baska bir surec kullaniyor`n", "halkada 0, tasan 1906, donanim tasmasi 0, acik`n", "halkada 0, tasan 1906, donanim tasmasi 0, bos`n", "kart +kart: bitti, cikis 0", "kart +kart: bitti, cikis 1", "seri satiri: bitti", "NOT:Panik", "NOT:Sayfa hatasi")
       BekleSonra = {
           $g = Join-Path $kok "build\test\sahte-kart.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           if ($t -notmatch "sahte kart: 12/12 satir tamam") { "sahte kart: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|sahte kart:" }) -join " / ") }
       }
       SeriGirdi = "calistir -o kart sor ping`r$([char]1)calistir -o +kart kart`r$([char]1)calistir -o +kart kart sor`r$([char]1)calistir -o +kart kart dinle 0`r$([char]1)calistir -o +kart kart sor ping`r$([char]1)calistir -o +kart kart sor bilgi`r$([char]1)calistir -o +kart kart sor led 1`r$([char]1)calistir -o +kart kart sor yanki $([char]0x011F)$([char]0x00FC)$([char]0x015F)$([char]0x0130)$([char]0x0131) merhaba`r$([char]1)calistir -o +kart kart sor sessiz`r$([char]1)calistir -o +kart kart sor uzun`r$([char]1)calistir -o +kart kart dinle 3000 akis 300`r$([char]1)calistir -o +kart kart yaz sel 6000`r$([char]1)bekle 1500`r$([char]1)kart`r$([char]1)calistir -o +kart kart_sinama bos`r$([char]1)kart sor ping`r$([char]1)calistir +kart kart dinle 60000`r$([char]1)bekle 300`r$([char]1)calistir -o +kart kart sor ping`r$([char]1)calistir -o +kart kart_sinama mesgul`r$([char]1)kart`r$([char]1)oldur kart`r$([char]1)kart`r$([char]1)calistir -o +kart kart sor ping`r$([char]1)ps`r$([char]1)calistir -o +kart kart sohbet`r$([char]2)ping`r$([char]2)selam`r$([char]2).cik`r$([char]1)calistir -o +kart kart yaz bitti`r$([char]1)calistir -o +ag kart sor ping`r$([char]1)ps`rbitti`r" }
    # Seri cizici: /prog/cizici karttan gelen "ad:deger" satirlarini kanal kanal cizer; sahte kart 115200 baud hizinda
    # sinus ve kare dalga yollar. Ikinci kosu 900 ornekle halkayi sarar (son 600 gorunur) ve sabit y araligi kullanir.
    @{ Ad = "cizici";    Test = "";          Bellek = "512M"; Sure = 180; SahteKart = "cizici"
       QemuEk = @("-chardev", "socket,id=kart0,host=127.0.0.1,port=$kart_port,server=on,wait=off", "-serial", "chardev:kart0")
       Bekle = @("cizici: kart izni yok; calistir +kart +ekran cizici ... ile baslatin", "cizici: ekran izni yok; calistir +kart +ekran cizici ... ile baslatin", "kullanim: cizici [-n adet] [-y alt:ust] [karta komut...]",
                 "cizici: 400 ornek, 2 kanal (sin kare), atlanan 2, fazla 0, tasan 0, y -100..100", "cizici: 900 ornek, 2 kanal (sin kare), atlanan 2, fazla 0, tasan 0, y -200..200",
                 "pencere 3: cizici 322,213 732x470 surec ", "cizici: bitti, cikis 3", "cizici +kart: bitti, cikis 2", "cizici +kart: bitti, cikis 3", "cizici +ekran +kart: olduruldu", "kart: 6 bayt gonderildi", "seri satiri: bitti", "NOT:Panik", "NOT:Sayfa hatasi")
       EkranPiksel = @(@(422, 357, 64, 208, 240), @(447, 527, 64, 208, 240), @(437, 450, 64, 208, 240), @(412, 442, 240, 192, 64), @(417, 392, 240, 192, 64), @(417, 396, 240, 192, 64),
                       @(430, 300, 24, 24, 40), @(1012, 300, 16, 16, 24), @(411, 442, 16, 16, 24), @(414, 250, 240, 192, 64), @(1011, 527, 64, 208, 240))
       BekleSonra = {
           $g = Join-Path $kok "build\test\sahte-kart.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           $sm = Get-Content (Join-Path $kok "build\test\seri.log") -Raw
           foreach ($c in @(@("kullanim: cizici", 2), @("cizici: kart izni yok", 1), @("cizici: ekran izni yok", 1))) {
               if (([regex]::Matches($sm, [regex]::Escape($c[0]))).Count -ne $c[1]) { "$($c[0]) $($c[1]) kez olmali" }
           }
           if ($t -notmatch "sahte kart: 3/3 satir tamam") { "sahte kart: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|sahte kart:" }) -join " / ") }
       }
       SeriGirdi = "calistir -o cizici`r$([char]1)calistir -o +kart cizici -n 0 dalga 5`r$([char]1)calistir -o +kart cizici -y 5:5`r$([char]1)calistir -o +kart cizici dalga 10`r$([char]1)calistir +kart +ekran cizici -n 400 dalga 400`r$([char]1)bekle 6000`r$([char]1)pencere`r$([char]1)oldur cizici`r$([char]1)calistir +kart +ekran cizici -n 900 -y -200:200 dalga 900`r$([char]1)bekle 8000`r$([char]1)pencere`r$([char]1)ps`r$([char]1)calistir -o +kart kart yaz bitti`rbitti`r" }
    # Mantik analizoru: /prog/mantik karttan gelen onaltilik ornekleri (satir basina bir ya da birden cok) kanal kanal
    # kare dalga olarak cizer. Uc kosu: hep yuksek D4 kenar uretmez, tetik gelmez (-n 50), serbest 598 ornek (-k 6, satir ortasinda), D5 yukselen kenar tetigi
    # (60 ornek oncesi, 540 sonrasi; satir ortasinda biter, kart birakilir). Her kanal icin kenar, yuksek orani, periyot ve -f ile frekans.
    @{ Ad = "mantik";    Test = "";          Bellek = "512M"; Sure = 180; SahteKart = "mantik"
       QemuEk = @("-chardev", "socket,id=kart0,host=127.0.0.1,port=$kart_port,server=on,wait=off", "-serial", "chardev:kart0")
       Bekle = @("mantik: kart izni yok; calistir +kart +ekran mantik ... ile baslatin", "mantik: ekran izni yok; calistir +kart +ekran mantik ... ile baslatin", "kullanim: mantik [-n adet] [-k kanal] [-t <kanal>y|d] [-f hz] [karta komut...]",
                 "mantik: 50 ornek, 8 kanal, atlanan 0, tasan 0, tetik D4 yukselen gelmedi`nmantik: D0 kenar 4, yuksek %40, periyot 20 ornek, 50 Hz`nmantik: D1 kenar 2, yuksek %40`nmantik: D2 kenar 1, yuksek %20`nmantik: D3 kenar 1, yuksek %10`nmantik: D4 sabit 1`nmantik: D5 sabit 0`nmantik: D6 sabit 0`nmantik: D7 sabit 0`n",
                 "mantik: 598 ornek, 6 kanal, atlanan 3, tasan 0, tetik yok`nmantik: D0 kenar 59, yuksek %49.8, periyot 20 ornek, 5 kHz`nmantik: D1 kenar 29, yuksek %49.8, periyot 40 ornek, 2.5 kHz`nmantik: D2 kenar 14, yuksek %46.8, periyot 80 ornek, 1.25 kHz`nmantik: D3 kenar 23, yuksek %10, periyot 50 ornek, 2 kHz`nmantik: D4 sabit 1`nmantik: D5 kenar 1, yuksek %49.4`n",
                 "mantik: 842 ornek, 8 kanal, atlanan 3, tasan 0, tetik D5 yukselen, ornek 302`nmantik: D0 kenar 60, yuksek %50, periyot 20 ornek, 2 MHz`nmantik: D1 kenar 30, yuksek %50, periyot 40 ornek, 1 MHz`nmantik: D2 kenar 15, yuksek %47, periyot 80 ornek, 500 kHz`nmantik: D3 kenar 24, yuksek %10, periyot 50 ornek, 800 kHz`nmantik: D4 sabit 1`nmantik: D5 kenar 1, yuksek %90`nmantik: D6 sabit 0`nmantik: D7 sabit 0`n",
                 "pencere 4: mantik 346,237 732x470 surec ", "mantik: bitti, cikis 3", "mantik +kart: bitti, cikis 2", "mantik +kart: bitti, cikis 3", "mantik +ekran +kart: olduruldu", "kart: 6 bayt gonderildi", "seri satiri: bitti", "NOT:Panik", "NOT:Sayfa hatasi")
       EkranPiksel = @(@(451, 303, 240, 192, 64), @(455, 331, 240, 192, 64), @(454, 318, 240, 192, 64), @(451, 331, 24, 24, 40), @(455, 304, 24, 24, 40), @(464, 332, 240, 192, 64), @(454, 303, 240, 192, 64), @(451, 304, 240, 192, 64), @(495, 345, 64, 208, 240), @(488, 373, 64, 208, 240), @(494, 360, 64, 208, 240), @(495, 373, 24, 24, 40), @(488, 346, 24, 24, 40), @(494, 374, 64, 208, 240), @(514, 345, 64, 208, 240), @(495, 346, 64, 208, 240), @(555, 387, 240, 96, 160), @(525, 415, 240, 96, 160), @(554, 402, 240, 96, 160), @(555, 415, 24, 24, 40), @(525, 388, 24, 24, 40), @(554, 416, 240, 96, 160), @(594, 387, 240, 96, 160), @(555, 388, 240, 96, 160), @(595, 429, 96, 224, 112), @(562, 457, 96, 224, 112), @(594, 444, 96, 224, 112), @(595, 457, 24, 24, 40), @(562, 430, 24, 24, 40), @(594, 458, 96, 224, 112), @(599, 429, 96, 224, 112), @(595, 430, 96, 224, 112), @(599, 471, 240, 192, 64), @(599, 499, 24, 24, 40), @(599, 472, 240, 192, 64), @(666, 513, 64, 208, 240), @(666, 541, 24, 24, 40), @(666, 514, 64, 208, 240), @(673, 583, 240, 96, 160), @(673, 556, 24, 24, 40), @(710, 625, 96, 224, 112), @(710, 598, 24, 24, 40), @(496, 570, 240, 64, 64), @(496, 486, 240, 64, 64), @(743, 339, 48, 48, 74), @(1036, 461, 16, 16, 24), @(1035, 471, 240, 192, 64))
       BekleSonra = {
           $g = Join-Path $kok "build\test\sahte-kart.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           $sm = Get-Content (Join-Path $kok "build\test\seri.log") -Raw
           foreach ($c in @(@("kullanim: mantik", 2), @("mantik: kart izni yok", 1), @("mantik: ekran izni yok", 1))) {
               if (([regex]::Matches($sm, [regex]::Escape($c[0]))).Count -ne $c[1]) { "$($c[0]) $($c[1]) kez olmali" }
           }
           if ($t -notmatch "sahte kart: 4/4 satir tamam") { "sahte kart: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|sahte kart:" }) -join " / ") }
       }
       SeriGirdi = "calistir -o mantik`r$([char]1)calistir -o +kart mantik -k 9`r$([char]1)calistir -o +kart mantik -k 5 -t 5y`r$([char]1)calistir -o +kart mantik mantik 10`r$([char]1)calistir +kart +ekran mantik -n 50 -t 4y -f 1000 mantik 50`r$([char]1)bekle 3000`r$([char]1)oldur mantik`r$([char]1)calistir +kart +ekran mantik -n 598 -k 6 -f 100000 mantik 600`r$([char]1)bekle 4000`r$([char]1)oldur mantik`r$([char]1)calistir +kart +ekran mantik -t 5y -f 40000000 mantik 900`r$([char]1)bekle 5000`r$([char]1)pencere`r$([char]1)ps`r$([char]1)calistir -o +kart kart yaz bitti`rbitti`r" }
    # TLS 1.3 istemcisi (https): host'taki tools/tls-sunucu.py 26 baglantiyi sirayla karsilar. Ilk dordu OpenSSL
    # (SNI, parmak izi yok / yanlis, 60 KB govde ve oturum biletleri), gerisi ham sunucu: parcali kayitlar ve dolgu,
    # KeyUpdate, CertificateRequest, bozuk imza / Finished / ServerHello / uzanti / sira, RSA ve suresi dolmus
    # sertifika, sertifika girdisinde uzanti, imza algoritmasiz CertificateRequest, close_notify'siz kesilme ve uyari. Sunucu her baglantida istemcinin yolladigi uyariyi denetler.
    @{ Ad = "https";     Test = "";          Bellek = "512M"; Sure = 240; TlsSunucu = 18443
       QemuEk = @("-cpu", "max", "-rtc", "base=2030-05-06T07:08:00", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("https: izin yok; calistir +ag https ... ile baslatin", "https: bitti, cikis 3", "kullanim: https [-p <parmak izi>] [-a <ad>] <ip> <port> [yol]", "https +ag: bitti, cikis 2", "https: parmak izi 8E:6B:13:E2:9F:3C:91:E3:E4:21:D6:73:35:16:92:1F:42:B9:80:93:69:38:ED:0E:4F:6B:40:03:82:57:0D:75`nhttps: TLS 1.3 CHACHA20-POLY1305 X25519, ECDSA P-256, parmak izi dogrulandi`n", "RAIDEN-OSSL: GET /merhaba HTTP/1.0 | Host: raiden.test:18443 | sni raiden.test`nhttps: 98 bayt, sunucu duzgun kapatti`n", "https: parmak izi 8E:6B:13:E2:9F:3C:91:E3:E4:21:D6:73:35:16:92:1F:42:B9:80:93:69:38:ED:0E:4F:6B:40:03:82:57:0D:75`nhttps: sunucu dogrulanmadi; parmak izini baska yoldan denetleyip -p <iz> ile yeniden baglanin`n", "https: parmak izi 8E:6B:13:E2:9F:3C:91:E3:E4:21:D6:73:35:16:92:1F:42:B9:80:93:69:38:ED:0E:4F:6B:40:03:82:57:0D:75`nhttps: parmak izi tutmadi, beklenen 7B:79:D9:C3:4A:71:7F:E9:85:ED:90:6E:62:F2:CA:AB:0C:D6:E8:AF:36:17:F6:2E:0D:26:0C:E7:24:42:CD:E1`n", "https +ag: bitti, cikis 4", "satir 00999 xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx`nSON-SATIR`nhttps: 61052 bayt, sunucu duzgun kapatti`n", "RAIDEN-HAM normal: GET /normal HTTP/1.0 | Host: 10.0.2.2:18443`nhttps: 82 bayt, sunucu duzgun kapatti`n", "RAIDEN-HAM parcali: GET /parcali HTTP/1.0 | Host: raiden.test:18443`n", "RAIDEN-HAM guncelle: GET /guncelle HTTP/1.0 | Host: 10.0.2.2:18443`nGUNCEL-SON`n", "RAIDEN-HAM istek: GET /istek HTTP/1.0 | Host: 10.0.2.2:18443`n", "https: sertifika dogrulama imzasi gecersiz", "https: sunucu Finished tutmadi", "https: sunucu X25519 disinda grup istedi (HelloRetryRequest desteklenmiyor)", "https: protokol hatasi, gonderilen uyari 47", "https: protokol hatasi, gonderilen uyari 70", "https: protokol hatasi, gonderilen uyari 110", "https: protokol hatasi, gonderilen uyari 109", "https: protokol hatasi, gonderilen uyari 10", "https: sertifika anahtari ECDSA P-256 degil", "https: parmak izi 7B:79:D9:C3:4A:71:7F:E9:85:ED:90:6E:62:F2:CA:AB:0C:D6:E8:AF:36:17:F6:2E:0D:26:0C:E7:24:42:CD:E1`nhttps: sertifika gecerlilik disi: 2020-01-01 00:00:00 - 2021-01-01 00:00:00, saat 2030-05-06 07:", "YARIM`nhttps: ", " bayt, close_notify gelmeden kesildi", " bayt, sunucu uyari gonderdi, uyari 80`n", "https +ag: bitti, cikis 1", "https +ag: bitti, cikis 0", "seri satiri: bitti", "NOT:saat bilinmiyor", "NOT:Panik", "NOT:Sayfa hatasi")
       BekleSonra = {
           $g = Join-Path $kok "build\test\tls-sunucu.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw } else { "" }
           if ($t -notmatch "sunucu: 26/26 tamam") { "tls sunucusu: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|sunucu:|istisna" }) -join " / ") }
           if (([regex]::Matches($t, "istemci Finished dogru")).Count -ne 6 -or $t -notmatch "istemci KeyUpdate yolladi") { "tls sunucusu: istemci Finished ya da KeyUpdate eksik" }
           $sm = Get-Content (Join-Path $kok "build\test\seri.log") -Raw
           if (([regex]::Matches($sm, "kullanim: https")).Count -ne 4) { "https kullanim satiri 4 kez beklenirdi" }
           if ($t -notmatch "ossl: TLSv1.3 TLS_CHACHA20_POLY1305_SHA256 sni=raiden.test" -or ([regex]::Matches($t, "merhaba: sni=None")).Count -ne 21) { "tls sunucusu: SNI ya da paket yanlis" }
       }
       SeriGirdi = "calistir -o https 10.0.2.2 18443`r$([char]1)calistir -o +ag https -p 12:34 10.0.2.2 18443`r$([char]1)calistir -o +ag https -a k@t 10.0.2.2 18443`r$([char]1)calistir -o +ag https 10.0.2.2 18443 yol`r$([char]1)calistir -o +ag https -x 1 10.0.2.2 18443`r$([char]1)calistir -o +ag https -p 8E:6B:13:E2:9F:3C:91:E3:E4:21:D6:73:35:16:92:1F:42:B9:80:93:69:38:ED:0E:4F:6B:40:03:82:57:0D:75 -a Raiden.TEST 10.0.2.2 18443 /merhaba`r$([char]1)calistir -o +ag https 10.0.2.2 18443`r$([char]1)calistir -o +ag https -p 7b79d9c34a717fe985ed906e62f2caab0cd6e8af3617f62e0d260ce72442cde1 10.0.2.2 18443`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /buyuk`r$([char]1)ps`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /normal`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 -a raiden.test 10.0.2.2 18443 /parcali`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /guncelle`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /istek`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /imza_bozuk`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /bitti_bozuk`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /hrr`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /paket`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /surum_yok`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /sid`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /nokta`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /uzanti`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /sira`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /veri_bas`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /rsa`r$([char]1)calistir -o +ag https -p 7b79d9c34a717fe985ed906e62f2caab0cd6e8af3617f62e0d260ce72442cde1 10.0.2.2 18443 /sure`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /sh_artik`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /bitti_artik`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /sert_uzanti`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /istek_imzasiz`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /kesik`r$([char]1)calistir -o +ag https -p 8e6b13e29f3c91e3e421d6733516921f42b980936938ed0e4f6b400382570d75 10.0.2.2 18443 /uyari`r$([char]1)ps`rbitti`r" }
    # TLS 1.3 sunucusu: host'taki tools/tls-istemci.py 14 kez baglanir (10 bozuk ClientHello, ham istemciyle
    # yanlis Finished ve KeyUpdate, OpenSSL ile iki baglanti); istemcinin kendi sonucu BekleSonra'da okunur.
    @{ Ad = "tls";       Test = "";          Bellek = "512M"; Sure = 150; TlsIstemci = 18091
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18091-:8443", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("tls_sinama: izin yok dogru", "tls_sinama: bitti, cikis 0", "tls_sinama: 8443 dinleniyor",
                 "tls_sinama: baglanti 1: el sikisma reddedildi, gonderilen uyari 40, gelen uyari 0",
                 "tls_sinama: baglanti 2: el sikisma reddedildi, gonderilen uyari 70, gelen uyari 0",
                 "tls_sinama: baglanti 3: el sikisma reddedildi, gonderilen uyari 50, gelen uyari 0",
                 "tls_sinama: baglanti 4: el sikisma reddedildi, gonderilen uyari 109, gelen uyari 0",
                 "tls_sinama: baglanti 5: el sikisma reddedildi, gonderilen uyari 40, gelen uyari 0",
                 "tls_sinama: baglanti 6: el sikisma reddedildi, gonderilen uyari 50, gelen uyari 0",
                 "tls_sinama: baglanti 7: el sikisma reddedildi, gonderilen uyari 47, gelen uyari 0",
                 "tls_sinama: baglanti 8: el sikisma reddedildi, gonderilen uyari 47, gelen uyari 0",
                 "tls_sinama: baglanti 9: el sikisma reddedildi, gonderilen uyari 50, gelen uyari 0",
                 "tls_sinama: baglanti 10: el sikisma reddedildi, gonderilen uyari 47, gelen uyari 0",
                 "tls_sinama: baglanti 11: el sikisma reddedildi, gonderilen uyari 51, gelen uyari 0",
                 "tls_sinama: baglanti 12: el sikisma tamam (", "tls_sinama: satir MERHABA-HAM`ntls_sinama: satir SONRA`ntls_sinama: karsi taraf kapatti`n",
                 "tls_sinama: baglanti 13: el sikisma tamam (", "tls_sinama: satir MERHABA-TLS-13`ntls_sinama: satir IZ ", "tls_sinama: baglanti 14: el sikisma tamam (",
                 "tls_sinama: satir MERHABA-TLS-14`n", "tls_sinama: bitti`n", "tls_sinama +dinle: bitti, cikis 0", "seri satiri: bitti", "NOT:parmak izi farkli", "NOT:Panik")
       BekleSonra = {
           $g = Join-Path $kok "build\test\tls-istemci.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw } else { "" }
           if ($t -notmatch "istemci: 14/14 tamam") { "tls istemcisi: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|istemci:" }) -join " / ") }
       }
       SeriGirdi = "calistir tls_sinama sun 1`rbekle 1500`rcalistir +dinle tls_sinama sun 14`rbekle 40000`rps`rbitti`r" }
    # HTTP cozucu, form, cevap yazici, esleme kurallari (deneme haklari, belirtec) ve ozellik raporu/komut kuyrugu icin birim sinamasi.
    @{ Ad = "http";      Test = "";          Bellek = "512M"; Sure = 60
       Bekle = @("http_sinama: 200 durum dogru", "http_sinama: bitti, cikis 0", "seri satiri: bitti", "NOT:HATA", "NOT:Panik")
       SeriGirdi = "calistir http_sinama`rbekle 3000`rps`rbitti`r" }
    # AirBlade panosu: tools/airblade-istemci.py TLS uzerinden 32 baglantiyla sayfalari, bozuk istekleri, koken
    # denetimini, yanlis kodlari, kod yenilemeyi ve eslemeyi; ikinci calistirmada 9 hatada kilitlenmeyi sinar.
    # Parmak izini ve kodu seri.log'dan okur.
    @{ Ad = "airblade";  Test = "";          Bellek = "512M"; Sure = 240; AirbladeIstemci = 18092
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18092-:8443", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("airblade: +dinle izni gerekli", "airblade: 8443 dinleniyor", "airblade: istek 1 GET / -> 200", "airblade: istek 2 GET /logo.svg -> 200",
                 "airblade: istek 4 GET /durum -> 401", "airblade: istek 8 bozuk -> 501", "airblade: istek 9 bozuk -> 505", "airblade: istek 10 bozuk -> 400",
                 "airblade: istek 12 bozuk -> 431", "airblade: istek 13 bozuk -> 414", "airblade: istek 15 bozuk -> 413", "airblade: istek 16 bozuk -> 408",
                 "airblade: istek 17 POST /esle -> 403", "airblade: yanlis kod, kod yenilendi`nairblade: esleme kodu ", "airblade: cihaz eslendi`nairblade: istek 23 POST /esle -> 303",
                 "airblade: istek 27 GET / -> 403", "airblade: istek 28 POST /esle -> 409", "airblade: istek 29 GET / -> 200`nairblade: istek 30 GET / -> 403`nairblade: bitti`n",
                 "airblade: esleme kilitli`nairblade: istek 9 POST /esle -> 423", "airblade: istek 10 POST /esle -> 423`nairblade: bitti`n",
                 "airblade +dinle: bitti, cikis 0", "seri satiri: bitti", "NOT:airblade: istek 31 ", "NOT:el sikisma reddedildi", "NOT:Panik")
       BekleSonra = {
           $g = Join-Path $kok "build\test\airblade-istemci.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           Denetim-Karsilastir "airblade" @("uygulama surec N (airblade) acildi, yukleme kapali",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod x2, son T",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod, kod yenilendi",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod",
               "uygulama surec N (airblade) 10.0.2.2 eslendi",
               "uygulama surec N (airblade) kapandi",
               "uygulama surec N (airblade) acildi, yukleme kapali",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod x2, son T",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod, kod yenilendi",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod x2, son T",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod, kod yenilendi",
               "uygulama surec N (airblade) 10.0.2.2 yanlis kod x2, son T",
               "uygulama surec N (airblade) 10.0.2.2 kilitliyken deneme x2, son T",
               "uygulama surec N (airblade) kapandi")
           if ($t -notmatch "istemci: 42/42 tamam") { "airblade istemcisi: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|istemci:" }) -join " / ") }
       }
       SeriGirdi = "calistir airblade 1`rbekle 1500`rcalistir +dinle airblade 32`r$([char]2)bekle 60000`rbekle 15000`rcalistir +dinle airblade 10`r$([char]2)bekle 40000`rps`rdenetim`rbekle 2000`rbitti`r" }
    # AirBlade dosya aktarimi: ev sahibi /airblade (alt dizini ve konuk.txt ile) hazirlar; +yaz ile parcali ve Turkce adli yukleme, ayni ad,
    # koken/esleme/ad denetimleri, 8 MiB siniri, yarida kesilen yuklemenin silinmesi, indirme ve pano listesi.
    # Ev sahibi imaji fsck'den gecirir ve yuklenen 300000 bayti imajdan okuyup karsilastirir.
    @{ Ad = "aktarim";   Test = "";          Bellek = "512M"; Sure = 240; AirbladeIstemci = 18093; AirbladeKip = "aktarim1"
       Hazirla = { $i = Join-Path $kok "build\test\aktarim.img"; Fat32-Bicimle $i 64 1; Fat32-DizinKoy $i "" "airblade"; Fat32-DizinKoy $i "airblade" "alt"
                   Fat32-DosyaKoy $i "konuk.txt" ([Text.Encoding]::ASCII.GetBytes("RaidenOS tarafindan paylasildi")) "airblade" }
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18093-:8443", "-device", "virtio-net-pci,netdev=n0", "-drive", "if=none,id=d0,format=raw,file=build/test/aktarim.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("airblade: yukleme acik, /disk/airblade", "airblade: yuklendi veri.bin 300000", "airblade: yukleme yarida kaldi yarim.bin", "airblade: indirildi veri.bin",
                 "airblade: bitti", "airblade +yaz +dinle: bitti, cikis 0", "seri satiri: bitti", "NOT:el sikisma reddedildi", "NOT:indirme yarida", "NOT:Panik")
       BekleSonra = {
           $g = Join-Path $kok "build\test\airblade-istemci.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           Denetim-Karsilastir "airblade" @("uygulama surec N (airblade) acildi, yukleme acik",
               "uygulama surec N (airblade) 10.0.2.2 eslendi",
               "uygulama surec N (airblade) 10.0.2.2 eslenmeden /dosyalar",
               "uygulama surec N (airblade) 10.0.2.2 yuklendi 300000 veri.bin",
               "uygulama surec N (airblade) 10.0.2.2 yuklendi 17 T??rk??e ?????? & 'not'.txt",
               "uygulama surec N (airblade) 10.0.2.2 eslenmeden /yukle/x.bin",
               "uygulama surec N (airblade) 10.0.2.2 yukleme yarida yarim.bin",
               "uygulama surec N (airblade) 10.0.2.2 indirildi 300000 veri.bin",
               "uygulama surec N (airblade) 10.0.2.2 indirildi 17 T??rk??e ?????? & 'not'.tx...",
               "uygulama surec N (airblade) 10.0.2.2 eslenmeden /indir/veri.bin",
               "uygulama surec N (airblade) 10.0.2.2 indirildi 30 konuk.txt",
               "uygulama surec N (airblade) kapandi")
           if ($t -notmatch "istemci: 25/25 tamam") { "airblade istemcisi: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|istemci:" }) -join " / ") }
           $i = Join-Path $kok "build\test\aktarim.img"
           Fat32-Denetle $i
           $c = Fat32-DosyaOku $i "/airblade/veri.bin"
           $b = [IO.File]::ReadAllBytes((Join-Path $kok "build\test\aktarim-veri.bin"))
           if ($null -eq $c -or $c.Length -ne $b.Length -or [Convert]::ToBase64String($c) -ne [Convert]::ToBase64String($b)) { "yuklenen dosya imajda farkli" }
           if ($null -ne (Fat32-DosyaOku $i "/airblade/yarim.bin")) { "yarim yukleme diskte kaldi" }
       }
       SeriGirdi = "calistir +dinle +yaz airblade 26`r$([char]2)bekle 60000`rbekle 30000`rps`rdenetim`rbekle 2000`rbitti`r" }
    # Ayni imajla ikinci acilis, +yaz yok: dosyalar yeniden baslatmayi atlatmali, yukleme kapali olmali.
    @{ Ad = "aktarimikinci"; Test = "";      Bellek = "512M"; Sure = 150; AirbladeIstemci = 18093; AirbladeKip = "aktarim2"
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18093-:8443", "-device", "virtio-net-pci,netdev=n0", "-drive", "if=none,id=d0,format=raw,file=build/test/aktarim.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("airblade: yukleme kapali", "airblade: indirildi veri.bin", "airblade: cihaz bilgisi bozuk", "airblade: el sikisma reddedildi", "airblade: bitti", "airblade +dinle: bitti, cikis 0", "seri satiri: bitti", "NOT:Panik")
       BekleSonra = {
           $g = Join-Path $kok "build\test\airblade-istemci.log"
           $t = if (Test-Path $g) { Get-Content $g -Raw -Encoding UTF8 } else { "" }
           Denetim-Karsilastir "airblade" @("uygulama surec N (airblade) acildi, yukleme kapali",
               "uygulama surec N (airblade) 10.0.2.2 eslendi",
               "uygulama surec N (airblade) 10.0.2.2 indirildi 300000 veri.bin",
               "uygulama surec N (airblade) 10.0.2.2 eslenmeden /cihaz",
               "uygulama surec N (airblade) 10.0.2.2 cihaz bilgisi bozuk x3, son T",
               "uygulama surec N (airblade) 10.0.2.2 cihaz telefon, Android 14, Chrome 131 x2, son T",
               "uygulama surec N (airblade) 10.0.2.2 cihaz bilgisayar, Windows, Firefox 133",
               "uygulama surec N (airblade) 10.0.2.2 tls reddedildi",
               "uygulama surec N (airblade) kapandi")
           if ($t -notmatch "istemci: 13/13 tamam") { "airblade istemcisi: " + ((($t -split "`n") | Where-Object { $_ -match "HATA|istemci:" }) -join " / ") }
       }
       SeriGirdi = "calistir +dinle airblade 18`r$([char]2)bekle 40000`rps`rdenetim`rbekle 2000`rbitti`r" }
    # AirBlade ozellik acma/kapama: calistir -o ile on planda acilan AirBlade terminal satirlarini okur. Istemci Android
    # yardimci uygulamasinin yerine gecer: esler, ozellik durumunu yollar, gelen istegi uygular, uygulayamaz ya da reddeder.
    # Terminal tarafi: eslenmeden istek, desteklenmeyen ozellik, zaten acik, bekleyen istegin yerine gecme, cik.
    @{ Ad = "ozellik";   Test = "";          Bellek = "512M"; Sure = 150; AirbladeIstemci = 18094; AirbladeKip = "ozellik"
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18094-:8443", "-device", "virtio-net-pci,netdev=n0")
       Bekle = $ozellik_bekle + @("NOT:el sikisma reddedildi", "airblade: istek 3 POST /ozellik -> 200", "NOT:airblade: istek 4 POST")
       BekleSonra = { Ozellik-Denetle @() "istemci: 12/12 tamam" }
       SeriGirdi = $ozellik_girdi }
    # Ayni akis, istemci Android uygulamasinin kendi Protokol/Baglanti siniflari (masaustu JDK, TLS 1.3): birim
    # sinamasi, parmak izini sabitleme (yanlis izle el sikisma reddedilir), eslenmeden 401.
    @{ Ad = "yardimci";  Test = "";          Bellek = "512M"; Sure = 150; AirbladeIstemci = 18095; AirbladeKip = "java"
       QemuEk = @("-cpu", "max", "-netdev", "user,id=n0,hostfwd=tcp:127.0.0.1:18095-:8443", "-device", "virtio-net-pci,netdev=n0")
       Bekle = $ozellik_bekle + @("airblade: el sikisma reddedildi", "airblade: istek 4 POST /ozellik -> 200", "NOT:airblade: istek 5 POST")
       BekleSonra = { Ozellik-Denetle @("10.0.2.2 tls reddedildi") "birim: 19/19 tamam[\s\S]*istemci: 13/13 tamam" }
       SeriGirdi = $ozellik_girdi }
    @{ Ad = "tab";      Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("tamamlama oz sinama: 30 durum dogru", "raiden# sha256 /prog/zayif_hedef ", "  /prog/zayif_hedef", "  C++:", "raiden# ls /prog/", "tcp_sinama", "  /veri/ab", "C++ ve ELF, halka 3'te calisiyor", "kala`b `b`b `b`b `b`b `bz yaz /veri/c UC", "  /veri/c", "7006652", "seri satiri: bitti", "NOT:Panik")
       SeriGirdi = (("sha`t/prog/zayif_h`t", "p`t`t`t`t", "ls /pr`t", "+yaz yaz /veri/a BIR", "+yaz yaz /veri/ab IKI", "sha256 /veri/a`t", "calistir cpp_s`t bir iki",
                     "+ya`t`t yaz /veri/c UC", "sha256 /veri/c") -join "`r$([char]1)") + "`r$([char]1)rs`r$([char]2)pr`tint(1234 * 5678)`r.cik`r$([char]1)bitti`r" }
    # Komut gecmisi: seri hatta ESC [ A / ESC [ B (ve ESC O A), klavyede ok tuslari. Ard arda ayni satir bir kez
    # yazilir, en eskiden geriye gidilmez, asagi ok yarim satiri geri getirir. Parola ve root gecisi gecmise girmez.
    @{ Ad = "gecmis";    Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Bekle = @("tasl`b `b`b `b`b `b`b `babc1`b `b`b `b`b `b`b `btaslx", "seri satiri: taslx", "1042", "root oturumu acildi", "seri satiri: bitti", "NOT:seri satiri: raiden", "NOT:Panik")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $n = [regex]::Matches($seri, "seri satiri: abc1 ").Count
           if ($n -ne 3) { "abc1 $n kez, 3 olmali" }
           $n = [regex]::Matches($seri, "seri satiri: def ").Count
           if ($n -ne 2) { "def $n kez, 2 olmali" }
           $r = $seri.IndexOf("root oturumu acildi"); $d = $seri.IndexOf("seri satiri: def")
           if ($r -ge 0 -and $seri.IndexOf("seri satiri: abc", $r) -ge 0) { "root gecisinde gecmis silinmedi" }
           if ($r -lt 0 -or $d -lt $r -or $seri.Substring($r, $d - $r) -match "seri satiri: [^ ]") { "root girisinden sonra yukari ok satir getirdi" }
           $c = $seri.IndexOf("raiden# cik`n"); $b = $seri.IndexOf("seri satiri: bitti")
           if ($c -lt 0 -or $b -lt $c -or $seri.Substring($c, $b - $c) -match "seri satiri: [^ ]") { "root cikisindan sonra yukari ok satir getirdi" }
       }
       SeriGirdi = ("abc1`r$([char]1)abc2`r$([char]1)abc2`r$([char]1)$([char]27)[A$([char]27)[A`r$([char]1)" +
                    "tasl$([char]27)[A$([char]27)[Bx`r$([char]1)" + ("$([char]27)[A" * 9) + "`r$([char]1)" +
                    "rs`r$([char]2)$([char]27)[Aprint(1000+42)`r.cik`r$([char]1)" +
                    "root`r$([char]27)[Araiden`r$([char]1)$([char]27)[A`r$([char]1)def`r$([char]1)$([char]27)OA`r$([char]1)" +
                    "cik`r$([char]1)$([char]27)[A$([char]27)[A`r$([char]1)bitti`r") }
    @{ Ad = "gecmisk";   Test = "";          Bellek = "512M"; Sure = 90; Bekle = "klavye satiri: z"
       Tuslar = @("a", "b", "c", "ret", "dur:300", "x", "y", "ret", "dur:300", "up", "up", "ret", "dur:300", "up", "up", "up", "down", "ret", "dur:300", "z", "ret")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $n = [regex]::Matches($seri, "klavye satiri: abc ").Count
           if ($n -ne 2) { "abc $n kez, 2 olmali" }
           $n = [regex]::Matches($seri, "klavye satiri: xy ").Count
           if ($n -ne 2) { "xy $n kez, 2 olmali" }
       } }
    @{ Ad = "tabgizli";  Test = "";          Bellek = "512M"; GirisYok = $true; Bekle = @("raiden# denetim", "NOT:denetim: root ister", "seri satiri: bitti")
       SeriGirdi = "root`rr`taiden`r$([char]1)denetim`r$([char]1)bitti`r" }
    @{ Ad = "tabklv";    Test = "";          Bellek = "512M"; Bekle = @("yardim              bu liste", "klavye satiri: x")
       Tuslar = @("y", "a", "r", "tab", "ret", "bekle", "x", "ret") }
    @{ Ad = "fare";      Test = "";          Bellek = "512M"; Bekle = @("Fare      : PS/2, tekerlekli", "fare oz sinama: 11 paket", ", dx 30, dy 40, tekerlek 1, dugmeler 1, kayip 0", "fare: 0 olay", "fare x`nkullanim: fare`n", "klavye x`nkullanim: klavye`n", "imlec x`nkullanim: imlec`n", "kart`nkart: COM2 yok`n", "klavye`nklavye: Num Lock kapali, Caps Lock kapali, Scroll Lock kapali; LED sonuk onayli; olu tus yok; kayip 0`n", "fare`nfare: 1 olay, dx -7, dy 0, tekerlek 0, dugmeler 0, kayip 0`n", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:okunamadi", "NOT:yanit vermedi")
       Tuslar = @("num_lock", "dur:300", "mon:mouse_move 10 15", "mon:mouse_move 20 25 -1", "mon:mouse_button 1", "mon:mouse_button 0", "mon:mouse_move 0 0")
       SeriGirdi = "bekle 500`rfare`rfare`rfare x`rklavye x`rimlec x`rkart`rklavye`r$([char]1)$([char]6)mouse_move -7 0$([char]6)bekle 300`r$([char]1)fare`rbitti`r" }
    @{ Ad = "faretasma"; Test = "";          Bellek = "512M"; Sure = 60; Bekle = @("fare: 63 olay, dx 63, dy 0, tekerlek 0, dugmeler 0, kayip 7", "seri satiri: bitti", "NOT:Sayfa hatasi")
       Tuslar = @(1..70 | ForEach-Object { "mon:mouse_move 1 0" })
       SeriGirdi = "bekle 500`rfare`rbitti`r" }
    @{ Ad = "fareklv";   Test = "";          Bellek = "512M"; Bekle = @(", dx 10, dy 12, tekerlek 0, dugmeler 0, kayip 0", "klavye satiri: x", "NOT:Sayfa hatasi")
       Tuslar = @("mon:mouse_move 3 4", "f", "mon:mouse_move 3 4", "a", "mon:mouse_move 3 4", "r", "e", "mon:mouse_move 1 0", "bekle", "ret", "bekle", "x", "ret") }
    # Seri terminalden (RaidenTerminal) UTF-8: Türkçe harfler, yutulan ok tuşu
    # kaçış dizisi (ESC [ A), DEL ile geri silme, CR LF tek Enter. Harfler kod
    # noktasından: BOM'suz .ps1'i PowerShell 5.1 ANSI (cp1254) okur.
    @{ Ad = "seri";      Test = "";          Bellek = "512M"; Bekle = @("Seri alim : COM1 IRQ4", "seri satiri:", "[U+011F U+00FC U+015F U+0130 U+0131 U+0020 U+006F]", "[U+01F600 U+0061 U+10FFFF]")
       SeriGirdi = "$([char]0x11F)$([char]0xFC)$([char]0x15F)$([char]0x130)$([char]0x131)$([char]0x1B)[A ok$([char]0x7F)`r`n$([char]0xD83D)$([char]0xDE00)a$([char]0xDBFF)$([char]0xDFFF)`r`n" }
    # Ağ kartı 0. veri yolunda (geçiş dönemi kimliği): ARP sorusu gider, kullanıcı
    # ağının geçidi cevaplar, cevap kesmeyle gelir.
    @{ Ad = "ag";        Test = "";          Bellek = "512M"; Bekle = @("1AF4:1000 Ethernet", "Ag karti  : virtio-net, MAC 52:54:00:12:34:56", "10.0.2.2 ARP -> 52:55:0A:00:02:02", "Cekirdek bekliyor")
       QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0") }
    # Kabuk: geçide ping cevap alır; kimsenin olmadığı adres ARP'de takılır,
    # bozuk komut kullanım yazar, bilinmeyen satır eskisi gibi satır görevine düşer.
    @{ Ad = "ping";      Test = "";          Bellek = "512M"; Bekle = @("Ag        : 10.0.2.15/24", "ttl=255 sure=", "5 gitti, 5 geldi, %0 kayip", "ping 10.0.2.2 0`nkullanim: ping", "ping 10.0.2.2 101`nkullanim: ping", "adres cozulemedi", "1 gitti, 0 geldi, %100 kayip", "kullanim: ping", "10.0.2.2 = 52:55:0A:00:02:02", "10.0.2.3 = 52:55:0A:00:02:03", "/24, MAC 52:54:00:12:34:56", "kullanim: ag`n", "sira=1 mesgul: baska bir ping suruyor`n--- 1 gitti, 0 geldi", "sira=2 adres cozulemedi (ARP cevabi yok)`n--- 2 gitti, 0 geldi, %100 kayip`n", "seri satiri: selam", "NOT:0.0.0.0 = ")
       QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0"); SeriGirdi = "ag`r$([char]1)ping 10.0.2.2 5`r$([char]1)ping 10.0.2.2 0`r$([char]1)ping 10.0.2.2 101`r$([char]1)ping 10.0.2.3 1`r$([char]1)ping 10.0.2.99 1`r$([char]1)ping 999`r$([char]1)calistir +ag ping 10.0.2.99 2`r$([char]1)ping 10.0.2.2 1`r$([char]1)bekle 30000 ping`r$([char]1)ag`r$([char]1)ag fazla`r$([char]1)selam`r"; Sure = 90
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $s = [regex]::Matches($seri, "gelen   : (\d+) cerceve, \d+ bayt\r*\n  giden   : (\d+) cerceve")
           if ($s.Count -ne 2) { "ag cikti sayisi 2 olmali: $($s.Count)" }
           elseif ([long]$s[1].Groups[2].Value - [long]$s[0].Groups[2].Value -le [long]$s[1].Groups[1].Value - [long]$s[0].Groups[1].Value) { "yanitsiz ARP giden sayaca eklenmedi: $($s[0].Value) / $($s[1].Value)" }
           $p = [regex]::Match($seri, "((?:  sira=\d ttl=255 sure=\d+\.\d{3} ms\r*\n){5})--- 5 gitti, 5 geldi, %0 kayip; en az (\d+)\.(\d{3}) ms, ort (\d+)\.(\d{3}) ms, en cok (\d+)\.(\d{3}) ms")
           if (-not $p.Success) { "ping 5 satiri ya da ozeti yok" } else {
               $u = @([regex]::Matches($p.Groups[1].Value, "sure=(\d+)\.(\d{3})") | ForEach-Object { [long]$_.Groups[1].Value * 1000 + [long]$_.Groups[2].Value })
               $o = @(2, 4, 6 | ForEach-Object { [long]$p.Groups[$_].Value * 1000 + [long]$p.Groups[$_ + 1].Value })
               $bek = @(($u | Measure-Object -Minimum).Minimum, [math]::Floor(($u | Measure-Object -Sum).Sum / 5), ($u | Measure-Object -Maximum).Maximum)
               if ($u.Count -ne 5 -or $bek[0] -le 0 -or $o[0] -ne $bek[0] -or $o[1] -ne $bek[1] -or $o[2] -ne $bek[2]) { "ping ozeti tutarsiz: $($u -join ',') / $($o -join ',')" }
           }
       } }
    # TCP: QEMU kullanıcı ağında 10.0.2.2 hostun kendisidir. Host tarafında bu
    # betiğin açtığı dinleyici tek açık porttur; tarayıcı onu bulmalı, gerçek
    # bağlantı selamı okuyup yankıyı almalı, yerel ağ dışı tarama reddedilmeli.
    @{ Ad = "tcp";       Test = "";          Bellek = "512M"; Dinleyici = 18081; Sure = 90; Bekle = @("tara: izin yok", "baglan: izin yok", "uzun tarama basliyor", "tcp_sinama +tara: olduruldu", "  tara +tara: bitti, cikis 1", "(tara): sonlandirildi", "tara: yalnizca yerel ag", "kullanim: tara", "tara: ag.tara: izin yok", "18081 acik", "--- 1 acik", "baglandi: 10.0.2.2:18081", "RAIDEN-TEST-220", "YANKI:selam", "[karsi taraf kapatti]", "baglan: 30 bayt alindi", "tara +tara: bitti, cikis 0", "seri satiri: bitti")
       QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0"); SeriGirdi = ("calistir tara 10.0.2.2 18081`r$([char]1)calistir baglan 10.0.2.2 18081`r$([char]1)tara 10.0.2.2`r$([char]1)$([char]2)" +
                    # Tek çağrılık uzun tarama öldürülünce hemen bitmeli: ps "oluyor" değil "olduruldu" demeli.
                    "calistir +tara tcp_sinama 10.0.2.2 1 tara_kes`rbekle 500`roldur tcp_sinama`rps`r" +
                    # Aynı anda ikinci tarama reddedilir; öldürülen tarama yuvasını bırakır, sonraki çalışır.
                    "calistir +tara tara 10.0.2.2 1-200`r$([char]2)calistir +tara tara 10.0.2.2 1-200`r$([char]2)oldur tara`r" +
                    "calistir +tara tara 8.8.8.8`r$([char]2)calistir +tara tara 10.0.2.2 1-9999`r$([char]2)" +
                    "calistir +tara tara 10.0.2.2 18080-18083`rbekle 7000`rcalistir +ag baglan 10.0.2.2 18081 selam`rbekle 4000`rps`rbitti`r") }
    # Süreçler: ikisi aynı anda; biri çökerken öteki yazmaya devam eder, kabuk
    # ayakta kalır, sonsuz döngü öldürülür, bilinmeyen program reddedilir.
    @{ Ad = "surec";     Test = "";          Bellek = "512M"; Sure = 60; Bekle = @("Merhaba, halka 3'ten!", "C++ ve ELF, halka 3'te calisiyor", "(rodata_yaz): Sayfa hatasi (#PF)", "basladi: sayac", "sayac: tik", "(null_oku): Sayfa hatasi (#PF)", "(cli_dene): Genel koruma hatasi (#GP)", "dongu: calisiyor", "(dongu): sonlandirildi", "(sayac): sonlandirildi`n", "dongu: olduruldu", "merhaba: bitti, cikis 0", "null_oku: coktu, Sayfa hatasi", "cli_dene: coktu, Genel koruma hatasi (#GP)`n", "  KIMLIK  DURUM`n", "calistir: program yok", "seri satiri: bitti",
                 "oldur`nkullanim: oldur <kimlik|ad>`n", "oldur yok_boyle`noldur: boyle calisan bir surec yok`n", "oldur 99999`noldur: boyle calisan bir surec yok`n",
                 "oldur merhaba`noldur: boyle calisan bir surec yok`n", "oldur oldur`noldur: boyle calisan bir surec yok`n", "oldur 4294967296`noldur: boyle calisan bir surec yok`n", "oldur kabuk`noldur: boyle calisan bir surec yok`n", "bekle 300 dongu`nbekle: surec henuz bitmedi`nraiden> oldur dongu`n", "NOT:kabuk: calisiyor", "NOT:kabuk: surec bitti", "NOT:oldur sayac`noldur: boyle",
                 "NOT: ps: bitti", "NOT: ps: calisiyor", "NOT:oldur +oldur", "NOT:ps: baslatilamadi", "NOT:ps: yanit vermedi", "NOT:oldur: yanit vermedi", "NOT:oldur: surec henuz bitmedi")
       SeriGirdi = "calistir cpp_sinama bir iki`rcalistir rodata_yaz`rcalistir sayac`rcalistir merhaba`rcalistir null_oku`rcalistir cli_dene`rcalistir dongu`rcalistir yok`rps`roldur dongu`rps`roldur 18446744073709551901`roldur sayac`roldur`roldur yok_boyle`roldur 99999`roldur merhaba`roldur oldur`roldur 4294967296`roldur kabuk`rcalistir dongu`rbekle 300 dongu`roldur dongu`rbitti`r" }
    # Öbek: süreç sınırında (512M) ve sistemin yedeğinde (128M) durur. Bellek tutulurken
    # yeni süreç başlayabilmeli: yedeğin asıl işi bu; öldürülünce de geri dönmeli.
    @{ Ad = "obek";      Test = "";          Bellek = "512M"; Sure = 90; Bekle = @("obek_sinama: sinirda durdu, 256 MB", "obek_sinama: olduruldu", "Merhaba, halka 3'ten!", "merhaba: bitti, cikis 0", "seri satiri: bitti")
       SeriGirdi = "calistir obek_sinama tas`rbekle 8000`rcalistir merhaba`rbekle 500`roldur obek_sinama`rcalistir merhaba`rbekle 500`rps`rbitti`r" }
    # Kütüphane gerçek libstdc++ ile aynı metni üretmeli (özet std_sinama.cpp'de).
    # Bayt 1: kabuk istemi dönene dek bekle. Süzgeç: kaçış, C1, bozuk UTF-8 nokta olur.
    @{ Ad = "utf8";      Test = "";          Bellek = "512M"; Sure = 60; Bekle = @("yazi_sinama: a.[2Jb|..|..|.|...|....|.|$([char]0x11F)|$([char]0x250C)|$([char]0xD83D)$([char]0xDC26)|", "$(' ' * 510)$([char]0x11F)", "yazi_sinama: bitti, cikis 0", "yazi_sinama: izin yok", "ag`nAg karti yok.", "ping 10.0.2.2 1`nAg karti yok.", "seri satiri: bitti")
       SeriGirdi = "calistir yazi_sinama`rbekle 1000`rps`r$([char]1)ag`r$([char]1)ping 10.0.2.2 1`r$([char]1)bitti`r" }
    # Dosya sistemi kullanici tarafindan: bozuk isaretci ve yol, yetenek, kilit, 16 MB siniri;
    # olen surecin kilidi birakilir (tutan oldurulunce baskasi acabilir).
    @{ Ad = "dosya";     Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("dosya oz sinama:", "dosya_sinama: izinsiz tamam", "dosya_sinama: yazma tamam", "dosya_sinama: kilit tutuluyor", "dosya_sinama +yaz: olduruldu", "dosya_sinama: kilit birakilmis", "seri satiri: bitti", "NOT:dosya_sinama: adim", "NOT:Sayfa hatasi")
       SeriGirdi = "calistir dosya_sinama`rbekle 3000`rcalistir +yaz dosya_sinama yaz`rbekle 30000`rcalistir +yaz dosya_sinama tut`rbekle 1000`roldur dosya_sinama`rcalistir +yaz dosya_sinama sonra`rbekle 1000`rps`rbitti`r" }
    # fs modulu ve /bin araclari kabuktan: Turkce ad ve icerik, izin reddi, cikis kodlari;
    # betigin yazdigi betik sonraki surecte calisir.
    @{ Ad = "araclar";   Test = "";          Bellek = "512M"; Sure = 180; Bekle = @("yetenek: []", "yetenek: [yaz]", "fs.oku: /yok: dosya yok", "goreli: gecersiz deger", "fs.dizin: /veri/izin: izin yok; +yaz ile baslatin", "fs.yaz: /betik/sayilar.rai: izin yok; +yaz ile baslatin", "fs.yaz: /betik/sayilar.rai: salt okunur", "yazildi: true", "ayni: true", "eklendi: true", "boy: true", "parca: [6263]", "sonrasi: []", "cdizge: [cdef][gh.i][..][]", "cdizge duz: true", "yakalandi: fs.onaltilik: kullanim", "yakalandi: fs.cdizge: kullanim", "yakalandi: fs.cdizge: /yok: dosya yok", "onaltilik: c49f", "liste: uzun.txt,$([char]0x11F).txt", "fs.sil: /veri/alt: dizin bos degil", "silindi: true", "dosyalar: tamam", "dosyadan: arguman", "rs: bitti, cikis 7", "betik/", "bin/", "veri/", "hexdump.rai", "1125  /betik/sayilar.rai", "ls: fs.dizin_mi: /yok: dosya yok", "kullanim: cat", "cat: fs.oku: /yok: dosya yok", "mkdir: fs.dizin: /veri/izinsiz: izin yok; +yaz ile baslatin", "merhaba dunya", "T$([char]0xFC)rk$([char]0xE7)e $([char]0x11F)$([char]0xFC)$([char]0x15F)", "00000000  6d 65 72 68 61 62 61 20 64 75 6e 79 61 0a        |merhaba dunya.|", "0000000e", "00000020  ", "00000028", "rm: fs.sil: /betik/sayilar.rai: salt okunur", "rm: fs.sil: /veri/d: dizin bos degil", "seri satiri: +yok ls", "rs +yaz: bitti, cikis 1", "rs: bitti, cikis 2", "seri satiri: bitti", "NOT:hata beklenirdi", "NOT:false", "NOT:hata: tan", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = ("rs dosyalar.rai`r$([char]1)rs +yaz dosyalar.rai bir`r$([char]1)rs /veri/kendi.rai arguman`r$([char]1)ps`r$([char]1)" +
                    "ls /`r$([char]1)ls /bin`r$([char]1)ls /betik/sayilar.rai`r$([char]1)ls /yok`r$([char]1)cat`r$([char]1)cat /yok`r$([char]1)mkdir /veri/izinsiz`r$([char]1)" +
                    "+yaz mkdir /veri/d`r$([char]1)+yaz yaz /veri/d/a merhaba dunya`r$([char]1)cat /veri/d/a`r$([char]1)hexdump /veri/d/a`r$([char]1)hexdump /bin/rm.rai 40`r$([char]1)" +
                    "+yaz yaz /veri/d/$([char]0x11F) T$([char]0xFC)rk$([char]0xE7)e $([char]0x11F)$([char]0xFC)$([char]0x15F)`r$([char]1)cat /veri/d/$([char]0x11F)`r$([char]1)+yaz rm /veri/d/$([char]0x11F)`r$([char]1)" +
                    "+yaz rm /betik/sayilar.rai`r$([char]1)+yaz rm /veri/d`r$([char]1)+yaz rm /veri/d/a`r$([char]1)+yaz rm /veri/d`r$([char]1)ls /veri`r$([char]1)+yok ls`rps`rbitti`r") }
    # Duzenleyici: sistem icinde yazilan betik kaydedilir ve calisir. Girinti korunur, hatali
    # komut metni bozmaz; kaydetmeden cikis uyarir ve dosyaya dokunmaz; izin ve salt okunur
    # reddi icerigi kaybettirmez; Ctrl+D ve arka plan sureci takilmaz.
    @{ Ad = "duzenle";   Test = "";          Bellek = "512M"; Sure = 240; Bekle = @("kullanim: duzenle", "/veri/m.rai: yeni dosya", "1 | print(6 * 7)", "2 | print(kare(12))", "2 | fn kare(n):", "listele", "kullanim: l [a] [b]; 4 satir var", "kullanim: s <a> [b]; 4 satir var", "kullanim: d <n> <metin>; 4 satir var", "kullanim: e [n]; 4 satir var", "bilinmeyen komut", "3 |     return n * n", "4 | print(kare(11))", "2 satir", "kaydedilmedi; yine de cikmak icin c", "4 satir yazildi", "print(6 * 7)`nfn kare(n):`n    return n * n`nprint(kare(11))`n", "`n42`n121`n", "/veri/m.rai: 4 satir", "duzenle: fs.yaz: /veri/m.rai: izin yok; +yaz ile baslatin", "/veri/m.rai: kaydedilmeden cikildi", "/betik/sayilar.rai: kaydedilmeden cikildi", "/veri/kayitsiz: kaydedilmeden cikildi", "/veri/ctrl: kaydedilmeden cikildi", "cat: fs.oku: /veri/kayitsiz: dosya yok", "duzenle: fs.yaz: /betik/sayilar.rai: salt okunur", "1 | `n", "1 | $([char]0x130)$([char]0x131)  $([char]0x11F)`n", "$([char]0x11F)$([char]0xFC)$([char]0x15F)`nson`n", "/veri/arka: yeni dosya", "duzenle: fs.oku: /veri:", "rs +yaz: bitti, cikis 0", "rs: bitti, cikis 0", "rs: bitti, cikis 2", "seri satiri: bitti", "NOT:seri satiri: k", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = ("duzenle`r$([char]1)" +
                    "+yaz duzenle /veri/m.rai`r$([char]2)e`rprint(6 * 7)`rprint(kare(12))`rsilinecek`r.`rl`re 2`rfn kare(n):`r.`re 3`rreturn n`r.`rd 3     return n * n`rs 5`rd 4 print(kare(11))`r" +
                    "l 1 99`rs 99`rd x y`rd 99 y`re 99`rz`r?`rl 2 4`rb kare`rc`r?`rc`rk`rc`r$([char]1)" +
                    "cat /veri/m.rai`r$([char]1)rs /veri/m.rai`r$([char]1)" +
                    "duzenle /veri/m.rai`r$([char]2)s 1`rk`rc`rc`r$([char]1)duzenle /betik/sayilar.rai`r$([char]2)d 1 x`rc`rc`r$([char]1)cat /veri/m.rai`r$([char]1)" +
                    "+yaz duzenle /veri/kayitsiz`r$([char]2)e`ra`r.`rc`rc`r$([char]1)cat /veri/kayitsiz`r$([char]1)" +
                    "+yaz duzenle /betik/sayilar.rai`r$([char]2)k`rc`r$([char]1)" +
                    "+yaz duzenle /veri/t`r$([char]2)e`rx`r.`rd 1`rl`rd 1 $([char]0x130)$([char]0x131)  $([char]0x11F)`rl`rd 1 $([char]0x11F)$([char]0xFC)$([char]0x15F)`re`rson`r.`rk`rc`r$([char]1)cat /veri/t`r$([char]1)" +
                    "+yaz duzenle /veri/ctrl`r$([char]2)e`ra`r$([char]2)$([char]4)$([char]1)cat /veri/ctrl`r$([char]1)" +
                    "calistir rs /bin/duzenle.rai /veri/arka`r$([char]1)$([char]2)" +
                    "duzenle /veri`r$([char]1)ps`rbitti`r") }
    # Guvenlik araclari: ozet ve segmentler host araclariyla karsilastirilir (BekleSonra derlemeden
    # sonra hesaplanir). Tarama iki parcaya bolunen aralikta da bulur; izinsiz arac reddedilir.
    @{ Ad = "guvenlik";  Test = "";          Bellek = "512M"; Sure = 240; Dinleyici = @(18081, 23); QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("yakalandi: kripto.sha256: kullanim", "yakalandi: kripto.sha256_dosya: /yok: dosya yok", "yakalandi: fs.dizgeler: /yok: dosya yok", "yakalandi: fs.dizgeler: kullanim", "yakalandi: fs.frekans: /yok: dosya yok", "kripto: tamam", "kullanim: sha256", "sha256: kripto.sha256_dosya: /yok: dosya yok", "kullanim: strings", "strings: fs.dizgeler: kullanim", "kullanim: entropi", "/veri/bos: 0 bayt, 0", "kullanim: elf", "elf: /bin/elf.rai: ELF degil", "elf: /veri/kisa: kesik dosya", "elf: /veri/yarim: kesik dosya", "LOAD rwx 0x0000000000001000 dosya 16 bellek 32", "0x0000000060000000 r-- 0x0000000000000000 dosya 0 bellek 0", "2 segment", "dikkat: 1 segment hem yazilabilir hem calistirilabilir", "ELF64 x86-64, calistirilabilir, giris 0x0000000000001078", "ikili dosyalar yazildi", "`nxyz`nY$([char]0x131)ld$([char]0x131)r$([char]0x131)m $([char]0x11F)$([char]0xFC)$([char]0x15F)`n`tabcd`n", "`nY$([char]0x131)ld$([char]0x131)r$([char]0x131)m $([char]0x11F)$([char]0xFC)$([char]0x15F)`n`tabcd`nraiden# strings /veri/ikili 6", "23/tcp acik  telnet", " acik, 5 port", "YANKI:GET / HTTP/1.0`n", "elf: fs.onaltilik: /yok: dosya yok", "00000000  7f 45 4c 46 02 01 01", "tara: ag.tara: izin yok", "18081/tcp acik", "--- 1 acik, 4 port", "--- 1 acik, 258 port", "tara: ag.tara: yalnizca yerel ag", "kullanim: +tara tara", "baglan: ag.bagla: izin yok", "baglandi: 10.0.2.2:18081", "RAIDEN-TEST-220", "YANKI:selam dunya", "[karsi taraf kapatti]", "baglan: ag.bagla: ", "YANKI:GET /deneme HTTP/1.0`nHost: 10.0.2.2`nConnection: close`n`n", "http: ag.bagla: izin yok", "seri satiri: bitti", "NOT:yanlis ", "NOT:hata beklenirdi", "NOT:-7 port", "NOT:ag.tara: kullanim", "NOT:Sayfa hatasi", "NOT:terminate:")
       BekleSonra = {
           $h = { param($y) (Get-FileHash $y -Algorithm SHA256).Hash.ToLower() }
           $entropi = {
               param($y, $ad)
               $b = [IO.File]::ReadAllBytes($y)
               $say = New-Object int[] 256
               foreach ($x in $b) { $say[$x]++ }
               $g = 0.0
               foreach ($t in $say) { if ($t) { $p = $t / $b.Length; $g -= $p * [Math]::Log($p, 2) } }
               "${ad}: $($b.Length) bayt, " + ([Math]::Floor($g * 1000) / 1000).ToString([Globalization.CultureInfo]::InvariantCulture) + " bit/bayt"
           }
           $e = Join-Path $kok "build\user\tara.elf"
           $s = Join-Path $kok "user\rs\testler\sayilar.rai"
           $r = Join-Path $kok "build\user\rs.elf"
           "$(& $h $e)  /prog/tara"; "$(& $h $s)  /betik/sayilar.rai"; "$(& $h $r)  /prog/rs"
           # Entropi: ayni dosyalarda host hesabi, uc basamaga kesilmis.
           & $entropi $s "/betik/sayilar.rai"; & $entropi $r "/prog/rs"
           # Yazilabilir diziler: llvm-strings'in buldugu duz metinler bizde de olmali.
           & llvm-strings $e | Where-Object { $_ -cmatch '^[a-z ]{10,}$' } | Select-Object -First 8
           # Segmentler: llvm-readobj'un readelf biciminde dokumuyle ayni olmali.
           foreach ($elf in @($e, $r)) {
           $satirlar = & llvm-readobj --elf-output-style=GNU --file-headers --program-headers $elf
           $giris = @($satirlar | Where-Object { $_ -match "Entry point" })[0] -replace ".*0x", ""
           "giris 0x$($giris.PadLeft(16, '0'))"
           foreach ($l in $satirlar) {
               if ($l -match "^\s+(LOAD|GNU_STACK|GNU_RELRO|GNU_EH_FRAME|NOTE)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(.{3})") {
                   $f = $Matches[5]
                   $bay = "$(if ($f[0] -eq 'R') {'r'} else {'-'})$(if ($f[1] -eq 'W') {'w'} else {'-'})$(if ($f[2] -eq 'E') {'x'} else {'-'})"
                   "$($Matches[1]) $bay 0x$($Matches[2]) dosya $([Convert]::ToInt64($Matches[3], 16)) bellek $([Convert]::ToInt64($Matches[4], 16))"
               }
           }
           }
       }
       SeriGirdi = ("rs kripto.rai`r$([char]1)rs +yaz kripto.rai dosya`r$([char]1)" +
                    "sha256`r$([char]1)sha256 /prog/tara /betik/sayilar.rai /yok /prog/rs`r$([char]1)" +
                    "strings`r$([char]1)strings /prog/tara`r$([char]1)strings /prog/tara 0`r$([char]1)strings /prog/tara 900`r$([char]1)" +
                    "+yaz include fs`rfs.yaz(`"/veri/bos`", `"`")`rfs.yaz(`"/veri/kisa`", `"\u{7F}ELF`")`r.cik`r$([char]1)" +
                    "entropi`r$([char]1)entropi /betik/sayilar.rai /veri/bos /prog/rs`r$([char]1)" +
                    "rs +yaz ikiliyap.rai`r$([char]1)strings /veri/ikili 3`r$([char]1)strings /veri/ikili 6`r$([char]1)elf`r$([char]1)elf /prog/tara`r$([char]1)elf /prog/rs`r$([char]1)elf /veri/rwx`r$([char]1)elf /veri/yarim`r$([char]1)elf /bin/elf.rai`r$([char]1)elf /veri/kisa`r$([char]1)elf /yok`r$([char]1)hexdump /prog/tara 16`r$([char]1)" +
                    "tara 10.0.2.2 18080-18083`r$([char]1)+tara tara 10.0.2.2 18080-18083`r$([char]1)+tara tara 10.0.2.2 17825-18082`r$([char]1)+tara tara 10.0.2.2 20-24`r$([char]1)+tara tara 8.8.8.8 80-81`r$([char]1)+tara tara 10.0.2.2 9-1`r$([char]1)+tara tara 10.0.2.2 65535-65536`r$([char]1)+tara tara 10.0.2.2 x`r$([char]1)" +
                    "baglan 10.0.2.2 18081`r$([char]1)+ag baglan 10.0.2.2 18081 selam dunya`r$([char]1)+ag baglan 10.0.2.2 18099`r$([char]1)" +
                    "http 10.0.2.2 18081`r$([char]1)+ag http 10.0.2.2 18081 /deneme`r$([char]1)+ag http 10.0.2.2 18081`r$([char]1)ps`rbitti`r") }
    # UDP ve DNS: slirp bozuk saglamali paketi atar, cevap gelmesi saglamamizin kaniti. Sahte
    # sunucu kimligi ya da sorusu tutmayan, dongulu ve kesik cevaplar yollar; arac dusmemeli.
    @{ Ad = "dns";       Test = "";          Bellek = "512M"; Sure = 180; SahteDns = 18053; QemuEk = @("-cpu", "max", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("$('x' * 63).$('x' * 63).$('x' * 63).$('y' * 56).test A 2.5.3.0", "dns: gecersiz ad: $('x' * 63).$('x' * 63).$('x' * 63).$('y' * 57).test", "dns: ag.udp_ac: izin yok; rs +ag ile baslatin", "kullanim: +ag dns", "dns: gecersiz ad: a..test", "dns: gecersiz ad: $([char]0x11F).test", "a.test A 1.2.3.4 ttl 300", "a.test A 5.6.7.8 ttl 300", "2 adres", "cname.test CNAME hedef.test ttl 60", "cname.test A 9.9.9.9 ttl 300", "1 adres", "yok.test: ad bulunamadi", "dns: sunucu hatasi 2", "0 adres", "dikkat: cevap kesik (TC)", "kesik.test A 1.1.1.1 ttl 300", "dongu.test 10.0.2.2 18053`ndns: bozuk cevap", "ileri.test 10.0.2.2 18053`ndns: bozuk cevap", "kisa.test 10.0.2.2 18053`ndns: bozuk cevap", "a3.test 10.0.2.2 18053`ndns: bozuk cevap", "ust.test 10.0.2.2 18053`ndns: bozuk cevap", "dongu0.test 10.0.2.2 18053`ndns: bozuk cevap", "ust2.test 10.0.2.2 18053`ndns: bozuk cevap", "boy.test 10.0.2.2 18053`ndns: bozuk cevap", "a5.test 10.0.2.2 18053`ndns: bozuk cevap", "uzun.test 10.0.2.2 18053`ndns: bozuk cevap", "qd.test A 7.7.7.5 ttl 300", "az.test A 7.7.7.4 ttl 300", "NOT:boy 200", "kayip.test A 7.7.7.6 ttl 300", "$("c" * 63).test 10.0.2.2 18053`ndns: 10.0.2.2 cevap vermedi", "dns: gecersiz ad: $("c" * 64).test", "udpbekle: bekliyor", "(rs): sonlandirildi", "esc.test CNAME a.b ttl 1", "tur.test tur 28 boy 2 ttl 1", "dikkat: 1 yabanci cevap yok sayildi", "sahte.test A 7.7.7.7 ttl 300", "soru.test A 7.7.7.8 ttl 300", "qr.test A 7.7.7.9 ttl 300", "dns: 10.0.2.2 cevap vermedi", "dns: ag.udp_ac: kullanim", "kullanim: +ag dns <ad> [sunucu] [port]", "rs +ag: bitti, cikis 0", "seri satiri: bitti", "NOT:dikkat: rastgele", "NOT:udpbekle: ulasilmamali", "NOT:6.6.6", "NOT:a$([char]27)b", "NOT:Sayfa hatasi", "NOT:terminate:", "NOT:hata: ")
       BekleSonra = {
           # Kimlik sorgudan sorguya degismeli; sunucu kimligi adres olarak geri yollar.
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $k = @([regex]::Matches($seri, "kimlik\.test A 1\.1\.\d+\.\d+") | ForEach-Object { $_.Value })
           if ($k.Count -ne 2) { "iki kimlik.test cevabi" } elseif ($k[0] -eq $k[1]) { "kimlik tekrar etmemeli: $($k[0])" }
       }
       SeriGirdi = ("+ag dns kimlik.test 10.0.2.2 18053`r$([char]1)+ag dns kimlik.test 10.0.2.2 18053`r$([char]1)dns a.test 10.0.2.2 18053`r$([char]1)+ag dns`r$([char]1)+ag dns a..test`r$([char]1)+ag dns $([char]0x11F).test`r$([char]1)+ag dns a.test 10.0.2.2 x`r$([char]1)+ag dns a.test 999.1.1.1 18053`r$([char]1)" +
                    "$([char]5)+ag dns $('x' * 63).$('x' * 63).$('x' * 63).$('y' * 56).test 10.0.2.2 18053$([char]5)`r$([char]1)$([char]5)+ag dns $('x' * 63).$('x' * 63).$('x' * 63).$('y' * 57).test 10.0.2.2 18053$([char]5)`r$([char]1)" +
                    "+ag dns a.test 10.0.2.2 18053`r$([char]1)+ag dns cname.test 10.0.2.2 18053`r$([char]1)+ag dns yok.test 10.0.2.2 18053`r$([char]1)+ag dns hata.test 10.0.2.2 18053`r$([char]1)+ag dns bos.test 10.0.2.2 18053`r$([char]1)+ag dns kesik.test 10.0.2.2 18053`r$([char]1)" +
                    "+ag dns dongu.test 10.0.2.2 18053`r$([char]1)+ag dns ileri.test 10.0.2.2 18053`r$([char]1)+ag dns kisa.test 10.0.2.2 18053`r$([char]1)+ag dns a3.test 10.0.2.2 18053`r$([char]1)+ag dns ust.test 10.0.2.2 18053`r$([char]1)+ag dns esc.test 10.0.2.2 18053`r$([char]1)+ag dns tur.test 10.0.2.2 18053`r$([char]1)" +
                    "+ag dns dongu0.test 10.0.2.2 18053`r$([char]1)+ag dns ust2.test 10.0.2.2 18053`r$([char]1)+ag dns boy.test 10.0.2.2 18053`r$([char]1)+ag dns a5.test 10.0.2.2 18053`r$([char]1)+ag dns uzun.test 10.0.2.2 18053`r$([char]1)+ag dns qd.test 10.0.2.2 18053`r$([char]1)+ag dns az.test 10.0.2.2 18053`r$([char]1)" +
                    "+ag dns sahte.test 10.0.2.2 18053`r$([char]1)+ag dns soru.test 10.0.2.2 18053`r$([char]1)+ag dns qr.test 10.0.2.2 18053`r$([char]1)+ag dns sessiz.test 10.0.2.2 18053`r$([char]1)+ag dns kayip.test 10.0.2.2 18053`r$([char]1)" +
                    "+ag dns $("c" * 63).test 10.0.2.2 18053`r$([char]1)+ag dns $("c" * 64).test`r$([char]1)rs +ag udpbekle.rai`r$([char]2)$([char]3)$([char]1)ps`rbitti`r") }
    # ELF tablolari: gercek ikililer llvm-readobj ile ayni; dusmanca dosya araci dusurmez,
    # adlardaki ESC terminale gitmez.
    @{ Ad = "elftablo";  Test = "";          Bellek = "512M"; Sure = 240
       Bekle = @("kullanim: elf", "[0]  NULL 0x0000000000000000 dosya 0 boy 0 -", "[1] .yaz. PROGBITS 0x0000000000001000 dosya 64 boy 16 WAX", "[2] .symtab SYMTAB 0x0000000000000000 dosya 256 boy 48 -", "[3] .strtab STRTAB 0x0000000000000000 dosya 64 boy 10 -", "[4] .shstrtab STRTAB 0x0000000000000000 dosya 96 boy 33 -", "5 bolum", "dikkat: 1 bolum hem yazilabilir hem calistirilabilir", "0 0x0000000000000000 0 NOTYPE LOCAL UND ", "1 0x0000000000001000 16 FUNC GLOBAL 1 ana.[31m", "2 sembol, 0 tanimsiz", "bolum tablosu yok", "elf: /veri/e_kesik: kesik dosya", "elf: /veri/e_ent: bozuk bolum tablosu", "elf: /veri/e_strndx: bozuk ad tablosu", "sembol tablosu yok", "elf: /veri/e_bag: bozuk sembol tablosu", "elf: /veri/e_bagtur: bozuk sembol tablosu", "elf: /veri/e_es: bozuk sembol tablosu", "elf: /veri/e_boy: bozuk sembol tablosu", "elf: /veri/e_symkon: kesik dosya", "elf: /veri/e_dev: kesik dosya", "elf: /veri/e_tasma: kesik dosya", "elf: /veri/e_adkon: kesik dosya", "elf: /veri/e_strkon: kesik dosya", "[1] <bozuk ad> PROGBITS", "elf: fs.onaltilik: /yok: dosya yok", "seri satiri: bitti", "NOT:ana$([char]27)", "NOT:.yaz$([char]27)", "NOT:Sayfa hatasi", "NOT:terminate:", "NOT:hata:", "NOT:bilinmeyen")
       # -cmatch: Turkce yerelde duyarsiz [A-Z], I harfini (PROGBITS) kapsamaz.
       BekleSonra = {
           foreach ($ad in @("tara", "rs")) {
               $elf = Join-Path $kok "build\user\$ad.elf"
               $bolum = 0
               foreach ($l in (& llvm-readobj --elf-output-style=GNU --sections $elf)) {
                   if ($l -cmatch '^\s+\[\s*(\d+)\]\s+(\S*)\s+([A-Z_]+)\s+([0-9a-f]{16})\s([0-9a-f]+)\s([0-9a-f]+)\s[0-9a-f]+\s+([A-Z]*)\s+\d+\s+\d+\s+\d+$') {
                       $b = if ($Matches[7]) { $Matches[7] } else { "-" }
                       "[$($Matches[1])] $($Matches[2]) $($Matches[3]) 0x$($Matches[4]) dosya $([Convert]::ToInt64($Matches[5], 16)) boy $([Convert]::ToInt64($Matches[6], 16)) $b"
                       $bolum++
                   }
               }
               "$bolum bolum"
               $tanimsiz = 0; $toplam = 0
               foreach ($l in (& llvm-readobj --elf-output-style=GNU --symbols $elf)) {
                   if ($l -cmatch '^\s*(\d+):\s([0-9a-f]{16})\s+(\d+)\s(\w+)\s+(\w+)\s+\w+\s+(\w+)\s?(.*)$') {
                       "$($Matches[1]) 0x$($Matches[2]) $($Matches[3]) $($Matches[4]) $($Matches[5]) $($Matches[6]) $($Matches[7])"
                       if ($Matches[6] -eq "UND" -and $Matches[1] -ne "0") { $tanimsiz++ }
                       $toplam++
                   }
               }
               "$toplam sembol, $tanimsiz tanimsiz"
           }
       }
       SeriGirdi = ("rs +yaz ikiliyap.rai`r$([char]1)elf /prog/tara x`r$([char]1)elf /prog/tara bolum`r$([char]1)elf /prog/tara sembol`r$([char]1)elf /prog/rs bolum`r$([char]1)elf /prog/rs sembol`r" + ("$([char]2)" * 15) + "$([char]1)" +
                    "elf /veri/tablolu bolum`r$([char]1)elf /veri/tablolu sembol`r$([char]1)elf /veri/tablolu`r$([char]1)elf /veri/rwx bolum`r$([char]1)elf /veri/rwx sembol`r$([char]1)" +
                    "elf /veri/e_kesik bolum`r$([char]1)elf /veri/e_ent bolum`r$([char]1)elf /veri/e_strndx bolum`r$([char]1)elf /veri/e_soyulmus sembol`r$([char]1)elf /veri/e_bag sembol`r$([char]1)elf /veri/e_bagtur sembol`r$([char]1)" +
                    "elf /veri/e_es sembol`r$([char]1)elf /veri/e_boy sembol`r$([char]1)elf /veri/e_symkon sembol`r$([char]1)elf /veri/e_ad bolum`r$([char]1)elf /veri/e_dev bolum`r$([char]1)elf /veri/e_tasma bolum`r$([char]1)elf /veri/e_adkon bolum`r$([char]1)elf /veri/e_strkon sembol`r$([char]1)elf /yok bolum`r$([char]1)ps`rbitti`r") }
    # Paket yakalama: QEMU'nun kendi dokumu (filter-dump) bagimsiz tanik; hedef portun her cercevesi
    # bayt bayt ayni olmali. Tek sahip; olen surecin sahipligi birakilir, sonraki yeniden acar.
    @{ Ad = "yakala";    Test = "";          Bellek = "512M"; Sure = 120; Dinleyici = 18081
       QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-object", "filter-dump,id=d0,netdev=n0,file=$($kok -replace '\\', '/')/build/test/yakala.pcap")
       Bekle = @("paket: ag.yakala_ac: izin yok; +yakala ile baslatin", "kullanim: +yakala paket", "paket: ag.yakala_ac: mesgul", "-> ICMP 10.0.2.15 > 10.0.2.2 yanki istegi sira=1", "<- ICMP 10.0.2.2 > 10.0.2.15 yanki cevabi sira=1", "-> ARP soru 10.0.2.99 kim? (10.0.2.15)", "> 10.0.2.2:18081 [SYN] veri 0", "<- TCP 10.0.2.2:18081 > 10.0.2.15:", "[SYN,ACK] veri 0", "|RAIDEN-TEST-220..|", "|GET /yakala HTTP/1.0..Host: 10.0|", "^C", "[ACK,FIN]", "(rs): sonlandirildi", "rs +yakala: olduruldu", "rs +yakala: bitti, cikis 0", "tasma: en az 64=true, atilan=true, sirali=true, zaman=true", "ag.yakala_oku: once ag.yakala_ac", "tasma: bekliyor", "rs +ag +tara +yakala: olduruldu", "seri satiri: bitti", "NOT:tasma: kapali", "NOT:tasma: ulasilmamali", "NOT:bozuk cerceve", "NOT:Sayfa hatasi", "NOT:terminate:")
       BekleSonra = {
           $b = [IO.File]::ReadAllBytes((Join-Path $kok "build\test\yakala.pcap"))
           $k = 24
           while ($k + 16 -le $b.Length) {
               $n = [BitConverter]::ToInt32($b, $k + 8)
               $c = $b[($k + 16)..($k + 15 + $n)]
               $k += 16 + $n
               # Yalnizca IPv4 TCP ve 18081: yakalama bu trafik boyunca acikti.
               if ($n -lt 38 -or $c[12] -ne 8 -or $c[13] -ne 0 -or $c[23] -ne 6) { continue }
               $l4 = 14 + ($c[14] -band 15) * 4
               $s = $c[$l4] * 256 + $c[$l4 + 1]; $h = $c[$l4 + 2] * 256 + $c[$l4 + 3]
               if ($s -eq 18081 -or $h -eq 18081) { ($c | ForEach-Object { $_.ToString("x2") }) -join "" }
           }
       }
       SeriGirdi = ("paket`r$([char]1)+yakala paket abc`r$([char]1)" +
                    "calistir +yakala rs /bin/paket.rai`r$([char]1)$([char]2)" +
                    "+yakala paket 1`r$([char]1)ping 10.0.2.2 2`r$([char]1)ping 10.0.2.99 1`r$([char]1)$([char]2)" +
                    "oldur rs`r$([char]2)$([char]2)" +
                    # Trafik onde yakalanir, sessiz betik arkada; Ctrl+C sahipligi birakmali.
                    "calistir +ag rs trafik.rai 10.0.2.2 18081`r$([char]1)+yakala paket 0 x`r$([char]2)$([char]2)$([char]2)$([char]2)$([char]3)$([char]1)" +
                    # Taramanin 100 portu bitsin (~10 sn), uzun okuma Ctrl+C ile hemen kesilmeli.
                    "rs +ag +tara +yakala tasma.rai`r$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)$([char]3)$([char]1)" +
                    "calistir +yakala rs /bin/paket.rai 1`r$([char]1)$([char]2)ping 10.0.2.2 1`r$([char]1)$([char]2)ps`rbitti`r") }
    # Etkilesimli kip: beklenenler yerli derlemenin ayni girdiye verdigi cevaplar. Tur
    # arasi durum, cok satirli blok, Turkce harf, hatadan sonra devam; cikis uc yoldan:
    # .cik, Ctrl+D (girdi biter) ve Ctrl+C (donen dongu oldurulur, istem geri gelir).
    @{ Ad = "repl";      Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("RaidenScript 0.0.1-faz1", ">>> ", "1234000", "4101", "5929", "`"$([char]0x11F)$([char]0xFC)$([char]0x15F)$([char]0x130)`"", "ifade bekleniyordu", "tan$([char]0x131)ms$([char]0x131)z ad: 'tanimsiz'", "8200", ">>> .cik", ">>> `ngorusuruz", "^C", "(rs): sonlandirildi", "rs: olduruldu", "rs: bitti, cikis 0", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = ("rs`r1234 * 1000`rx = 4100`rx + 1`rfn kare(n):`r    return n * n`r`rkare(77)`r`"$([char]0x11F)$([char]0xFC)$([char]0x15F)`" + `"$([char]0x130)`"`r1 +`rtanimsiz`rx * 2`r.cik`r$([char]1)" +
                    "rs`r$([char]2)$([char]4)$([char]1)" +
                    "rs`rwhile true:`r    y = 1`r`r$([char]2)$([char]3)$([char]1)" +
                    "ps`rbitti`r") }
    # Kabuga dogrudan betik satiri: REPL acilir, satir ilk girdi olur. Blok ilk satirla
    # acilabilir; kabugun sozcuk sinirina takilan satir da gider; izin basa yazilir.
    # Duz sozcuk ve taninmayan izin kabukta kalir.
    @{ Ad = "dogrudan";  Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("1234000", "4101", "5929", "sekiz sozcugu asti", "$([string]::new([char]0x11F, 60))]son", "izin yok; +yaz ile baslatin", "`"tamam`"", "mod$([char]0xFC)l ad$([char]0x131) bekleniyordu", "^C", "(rs): sonlandirildi", "rs: olduruldu", "rs +yaz: bitti, cikis 0", "seri satiri: lss /bin", "seri satiri: +yok x = 1", "seri satiri: fort x", "seri satiri: +yaz", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = ("1234 * 1000`r.cik`r$([char]1)x = 4100`rx + 1`r.cik`r$([char]1)fn kare(n):`r    return n * n`r`rkare(77)`r.cik`r$([char]1)" +
                    "if 1 == 1 and 2 == 2 and 3 == 3 and 4 == 4:`r    print(`"sekiz sozcugu asti`")`r`r.cik`r$([char]1)" +
                    "print(`"[`" + `"$([string]::new([char]0x11F, 60))`" + `"]`" + `"son`")`r.cik`r$([char]1)" +
                    "include fs`rfs.yaz(`"/veri/e`", `"x`")`r.cik`r$([char]1)" +
                    "+yaz include fs`rfs.yaz(`"/veri/d`", `"ta`" + `"mam`")`rfs.oku(`"/veri/d`")`r.cik`r$([char]1)" +
                    "import`r.cik`r$([char]1)" +
                    "while true:`r    y = 1`r`r$([char]2)$([char]3)$([char]1)" +
                    "lss /bin`r+yok x = 1`rfort x`r+yaz`rps`rbitti`r") }
    # Ayni yollar klavyeden: sekiz bitlik tus olaylari da 3 ve 4'e donmeli.
    @{ Ad = "replk";     Test = "";          Bellek = "512M"; Sure = 60; Bekle = @("gorusuruz", "^C", "rs: bitti, cikis 0", "rs: olduruldu", "klavye satiri: x")
       Tuslar = @("r", "s", "ret", "bekle", "ctrl-d", "bekle", "r", "s", "ret", "bekle", "ctrl-c", "bekle", "p", "s", "ret", "bekle", "x", "ret") }
    # Betikten cekirdege: yetenekler capraz sinanir (+tara baglanamaz, +ag tarayamaz);
    # izinsiz cagri surec oldurmez, betigin yakaladigi hata olur. REPL de ayni kopruyu gorur.
    @{ Ad = "rsag";      Test = "";          Bellek = "512M"; Dinleyici = 18081; Sure = 120; QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("uyudu: true", "kimlik: true", "yetenek: []", "sys.uyu: kullanim", "sistem: tamam", "ag hatasi: ag.bagla: izin yok; rs +ag ile baslatin", "selam: RAIDEN-TEST-220", "cevap: YANKI:selam", "kapandi: true", "baglanti: tamam", "ag hatasi: ag.oku: gecersiz tanitici", "ag.bagla: kullanim", "ag.oku: ilk arguman", "ag: tamam", "tarama hatasi: ag.tara: izin yok; rs +tara ile baslatin", "acik: [18081]", "ag.tara: yalnizca yerel ag", "ag.tara: en cok 1024 port", "ag.tara: kullanim", "tarayici: tamam", "`"ag|k`"", "rs +ag: bitti, cikis 0", "rs +tara: bitti, cikis 0", "rs: bitti, cikis 1", "seri satiri: bitti", "NOT:hata beklenirdi", "NOT:ulasilmamali", "NOT:host geri", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = ("rs sistem.rai`r$([char]1)rs yakalanmaz.rai`r$([char]1)rs +tara ag.rai`r$([char]1)rs +ag ag.rai`r$([char]1)rs +ag tarayici.rai`r$([char]1)rs +tara tarayici.rai`r$([char]1)" +
                    "rs +ag`rinclude sys`rsys.yetenek() + `"|k`"`r.cik`r$([char]1)ps`rbitti`r") }
    # Varsayilan diller: RaidenScript ilk ve on kurulu; programlar listesi de onunla baslar.
    @{ Ad = "diller";    Test = "";          Bellek = "512M"; Bekle = @("diller x`nkullanim: diller`n", "programlar x`nkullanim: programlar`n", "`n  C++:`n  ag  airblade  baglan  bekle`n  cik  cizici  cpp_sinama  denetim`n", "`n  sinama:`n  merhaba  sayac  dongu  ayni_adres`n  cagri_sinama  null_oku", "NOT:katalog okunamadi", "NOT:yanit vermedi", "  1. RaidenScript  .rai  varsayilan, on kurulu; calistirici rs; istemde dogrudan yazilir, /bin araclari bu dilde", "  2. C++  .cpp .hpp .cc .c .h .inc; RaidenIDE'de duzenlenir, sistem icinde calistirici yok; /prog programlari host'ta derlenip imaja gomulur", "  9. Assembly  .s .asm; RaidenIDE'de duzenlenir, sistem icinde calistirici yok`n", "  RaidenScript (varsayilan, on kurulu): rs <dosya.rai>; /bin:", "seri satiri: bitti", "NOT:  10. ", "NOT:Panik")
       BekleSonra = {
           $sm = Get-Content (Join-Path $kok "build\test\seri.log") -Raw
           $r = $sm.IndexOf("RaidenScript (varsayilan, on kurulu)"); $c = $sm.IndexOf("`n  C++:")
           if ($r -lt 0 -or $c -lt $r) { "programlar: RaidenScript C++'tan once gelmeli" }
           if ($sm -notmatch "/bin:\r*\n  baglan  cat  devre  dns  duzenle .*\r*\n  http  ls  midas .*\r*\n  strings  tara  yaz\r*\n  C\+\+:") { "programlar: /bin araclari listelenmedi" }
       }
       SeriGirdi = "diller`rprogramlar`rdiller x`rprogramlar x`rbitti`r" }
    # Devre hesaplari (/bin/devre.rai): Ohm yasasi, bolucu, seri / paralel, RC, LED direnci, E12 / E24; SI onekli degerler.
    @{ Ad = "devre";     Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("kullanim: devre ohm V=<v> I=<a> R=<ohm> P=<w>  (ikisini verin)", "degerler: 4k7, 2.2k, 100n, 10uF, 5V, 20mA (p n u m k M G; R ondalik: 4R7)", "ohm: V 5 V, I 22.73 mA, R 220 ohm, P 113.6 mW", "ohm: V 94 V, I 20 mA, R 4.7 kohm, P 1.88 W", "ohm: V 5 V, I 50 mA, R 100 ohm, P 250 mW", "ohm: V 12 V, I 500 mA, R 24 ohm, P 6 W", "ohm: V 5 V, I 2 A, R 2.5 ohm, P 10 W", "devre: ohm: V, I, R, P'den tam iki tane verin", "devre: ohm: V iki kez verildi", "bolucu: Vout 3.333 V, oran 0.6667, akim 166.7 uA, R1'de 277.8 uW", "bolucu: Vout 4.858 V, oran 0.4049, akim 1.52 mA, R1'de 10.85 mW (10 kohm yukle, R2||yuk 3.197 kohm)", "seri: 3 direnc, toplam 5.92 kohm", "paralel: 3 direnc, toplam 1.303 kohm", "seri: 2 direnc, toplam 1.05 kohm", "ohm: V 1 kV, I 1 kA, R 1 ohm, P 999.9 kW", "rc: tau 1 ms, kesim frekansi 159.2 Hz, 5 tau 5 ms (%99.3 dolma)", "led: R 150 ohm; E12 150 ohm ile 20 mA, direncte 60 mW (en az 1/8 W)", "led: R 495 ohm; E12 560 ohm ile 17.68 mA, direncte 175 mW (en az 1/2 W)", "devre: led: kaynak gerilimi LED geriliminden buyuk olmali", "e12: 5 k icin alt 4.7 k, ust 5.6 k, en yakin 4.7 k (-6%)", "e24: 5 k icin alt 4.7 k, ust 5.1 k, en yakin 5.1 k (+2%)", "e12: 999 icin alt 820, ust 1 k, en yakin 1 k (+0.1%)", "e12: 4.7 k icin alt 4.7 k, ust 4.7 k, en yakin 4.7 k (+0%)", "devre: gecersiz deger: 1.2.3", "devre: gecersiz deger: 5x", "devre: deger sifirdan buyuk olmali: 0", "rc: tau 47 ps, kesim frekansi 3.386 GHz, 5 tau 235 ps (%99.3 dolma)", "rs: bitti, cikis 2", "rs: bitti, cikis 1", "seri satiri: bitti", "NOT:Panik", "NOT:hata: ")
       SeriGirdi = "devre`r$([char]1)devre ohm V=5 R=220`r$([char]1)devre ohm I=20mA R=4k7`r$([char]1)devre ohm P=0.25W R=100`r$([char]1)devre ohm V=12 P=6W`r$([char]1)devre ohm i=2A p=10W`r$([char]1)devre ohm V=5`r$([char]1)devre ohm V=5 V=3`r$([char]1)devre bolucu 5V 10k 20k`r$([char]1)devre bolucu 12 4k7 4k7 10k`r$([char]1)devre seri 1k 4k7 220R`r$([char]1)devre paralel 10k 4k7 2k2`r$([char]1)devre seri 1k 50R`r$([char]1)devre ohm V=999.96 R=1`r$([char]1)devre rc 10k 100n`r$([char]1)devre led 5V 2V 20mA`r$([char]1)devre led 12 2.1 20mA`r$([char]1)devre led 3.3 3.3 10mA`r$([char]1)devre e12 5k`r$([char]1)devre e24 5k`r$([char]1)devre e12 999`r$([char]1)devre e12 4k7`r$([char]1)devre ohm V=1.2.3 R=1`r$([char]1)devre ohm V=5x R=1`r$([char]1)devre ohm V=0 R=1`r$([char]1)devre rc 4R7 10p`r$([char]1)devre zener 5`r$([char]1)ps`rbitti`r" }
    @{ Ad = "rs";        Test = "";          Bellek = "512M"; Sure = 240; Bekle = @($rs_bekle) + @("rs: bitti, cikis 0", "rs: bitti, cikis 1", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:", "NOT:rs: dustu")
       SeriGirdi = "$($rs_girdi)ps`rbitti`r" }
    @{ Ad = "stdk";      Test = "";          Bellek = "512M"; Sure = 120; Bekle = @("std_sinama: ozet 11170893312430917491", "std_sinama: tamam", "std_sinama: bitti, cikis 0", "seri satiri: bitti", "NOT:std_sinama: dustu", "NOT:std_sinama: matematik")
       SeriGirdi = "calistir std_sinama`rbekle 30000`rps`rbitti`r" }
    @{ Ad = "obek128";   Test = "";          Bellek = "128M"; Sure = 90; Bekle = @("obek_sinama: sinirda durdu", "obek_sinama: olduruldu", "Merhaba, halka 3'ten!", "merhaba: bitti, cikis 0", "seri satiri: bitti", "NOT:calistir: program yok")
       SeriGirdi = "calistir obek_sinama tas`rbekle 8000`rcalistir merhaba`rbekle 500`roldur obek_sinama`rcalistir merhaba`rbekle 500`rps`rbitti`r" }
    # Yetenekler gerçek ağda: izinsiz reddedilir, izinliyle bağlantı çalışır; başkasının
    # tanıtıcısına dokunulamaz; öldürülen sürecin bağlantısı döner (4 yuva var, 5 kez tutulur).
    @{ Ad = "yetenek";   Test = "";          Bellek = "512M"; Dinleyici = 18081; Sure = 90; Bekle = @("tcp_sinama: izin yok", "RAIDEN-TEST-220", "YANKI:selam", "tcp_sinama: tamam", "baglanti tutuluyor", "4 yabanci tanitici reddedildi", "(tcp_sinama): sonlandirildi", "tcp_sinama: son baglanti tamam", "tcp_sinama +ag: bitti, cikis 0", "kullanim: calistir", "seri satiri: bitti")
       QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       SeriGirdi = ("calistir tcp_sinama 10.0.2.2 18081`rcalistir +ag tcp_sinama 10.0.2.2 18081`rbekle 2000`rcalistir +yok merhaba`r" +
                    "calistir +ag tcp_sinama 10.0.2.2 18081 tut`rbekle 1000`rcalistir +ag tcp_sinama yabanci`rbekle 500`roldur tcp_sinama`r" +
                    ("calistir +ag tcp_sinama 10.0.2.2 18081 tut`rbekle 400`roldur tcp_sinama`r" * 4) +
                    "bekle 500`rcalistir +ag tcp_sinama 10.0.2.2 18081 son`rbekle 3000`rps`rbitti`r") }
    # Aynı sınama her korumanın açık olduğu işlemciyle: SMEP ve SMAP altında da çekirdek
    # süreç belleğine yalnızca HHDM'den dokunmalı; öz sınama burada da geçmeli.
    @{ Ad = "smap";      Test = "";          Bellek = "512M"; Bekle = @("SMEP acik, SMAP acik", "surec oz sinama:", "Cekirdek bekliyor")
       QemuEk = @("-cpu", "max") }
    # Uretec: donanimli ve donanimsiz islemcide. Iki acilisin ornegi ayni cikmamali (tohum acilisa bagli).
    @{ Ad = "rastgele";  Test = "";          Bellek = "512M"; QemuEk = @("-cpu", "max")
       Bekle = @("Rastgele  : ChaCha20; kaynak RDSEED", "rastgele oz sinama:", "rastgele boy: 64 2 8192", "rastgele farkli: true", "rastgele hatalar: true true true true true", "rastgele kaynak: rdseed", "seri satiri: bitti", "NOT:kaynak zamanlama", "NOT:hata: ")
       BekleSonra = $acilislar_farkli
       SeriGirdi = ("rs rastgele.rai`r$([char]1)bitti`r") }
    # Iki arka plan sureci, cekirdegin kendi ciktisi (ps, ag, ping), bir on plan sureci ve o sirada
    # yazilan girdi: hicbir satir bolunmemeli.
    @{ Ad = "karisim";   Test = "";          Bellek = "512M"; Sure = 120; QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("rs: bitti, cikis 0", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           foreach ($h in "A", "B", "C") {
               $n = [regex]::Matches($seri, "#$h{900}").Count
               if ($n -ne 40) { "$h harfli 40 butun satir olmali, $n var" }
           }
           if ($seri.IndexOf("#B") -gt $seri.LastIndexOf("#A")) { "B, A bitmeden baslamadi: kabuk sira bulamamis" }
           # Iki yazan sira ile cikar: biri ceker alirsa digeri satirlar boyunca bekler.
           $sira = @([regex]::Matches($seri, "#([AB])\1{899}") | ForEach-Object { $_.Groups[1].Value })
           $gecis = 0; for ($i = 1; $i -lt $sira.Count; $i++) { if ($sira[$i] -ne $sira[$i - 1]) { $gecis++ } }
           if ($gecis -lt 30) { "A ve B sira ile yazmali: $gecis gecis" }
       }
       SeriGirdi = ("calistir rs satir.rai A`r$([char]1)calistir rs satir.rai B`r$([char]1)$([char]2)ps`r$([char]1)ag`r$([char]1)ping 10.0.2.2 1`r$([char]1)rs satir.rai C`ryazilan satir yazilan satir yazilan satir`r$([char]1)$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)ps`rbitti`r") }
    # Durmadan yazan surec kilidi tekelinde tutamaz: kabuk komut alir, oldur ve Ctrl+C isler.
    @{ Ad = "geveze";    Test = "";          Bellek = "512M"; Sure = 120
       Bekle = @("basladi: rs", "(rs): sonlandirildi", "rs: olduruldu", "^C", "seri satiri: bitti", "NOT:oldur: ", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           foreach ($h in "G", "H") { if ([regex]::Matches($seri, "#$h{900}").Count -lt 2) { "$h satiri yok" } }
           if ([regex]::Matches($seri, "#[GH]+") | Where-Object { $_.Length -ne 901 }) { "bolunmus satir var" }
       }
       SeriGirdi = ("calistir rs geveze.rai G`r$([char]2)$([char]2)$([char]2)oldur rs`r$([char]2)rs geveze.rai H`r$([char]2)$([char]2)$([char]2)$([char]3)$([char]2)ps`rbitti`r") }
    # Satir siniri: sinirda calisir, asan kisaltilmadan reddedilir (kisalmis komut baska is yapar),
    # geri silmeyle sinira inen gecerli olur. Biten on plan surecinden kalan yarim satir kabuga
    # gecer ve gorunur; Ctrl+C onu da atar.
    @{ Ad = "uzunsatir"; Test = "";          Bellek = "512M"; Sure = 120
       Bekle = @("sinirde", "gerisildi", "$((1..490 | ForEach-Object { "$([char]0xD83D)$([char]0xDC26)" }) -join '')son", "on plan uzun", "en cok 512 karakter`nraiden> ", "raiden> ps", "KIMLIK  DURUM", "seri satiri: bitti", "NOT:kesilmedi", "NOT:kisalmadi", "NOT:baslatilamadi", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $n = [regex]::Matches($seri, "satir cok uzun, calistirilmadi: en cok 512 karakter").Count
           if ($n -ne 2) { "iki satir cok uzun bildirimi olmali, $n var" }
       }
       SeriGirdi = ("$([char]5)$('print("sinir" + "de")'.PadRight(512))$([char]5)`r$([char]2).cik`r$([char]1)" +
                    "$([char]5)$('print("kesil" + "medi")'.PadRight(600))x$([char]5)`r$([char]1)" +
                    "$([char]5)$('print("geri" + "sildi")'.PadRight(515))$([char]5)$([char]8)$([char]8)$([char]8)`r$([char]2).cik`r$([char]1)" +
                    "$([char]5)print(`"$((1..490 | ForEach-Object { "$([char]0xD83D)$([char]0xDC26)" }) -join '')`" + `"son`")$([char]5)`r$([char]2).cik`r$([char]1)" +
                    "rs`r$([char]2)$([char]5)$('print("on plan" + " uzun")'.PadRight(512))$([char]5)`r$([char]2)" +
                    "$([char]5)$('print("kisal" + "madi")'.PadRight(600))x$([char]5)`r.cik`r$([char]1)ls a b c d e f g`r$([char]1)" +
                    "rs satir.rai C`r$([char]2)ps$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)$([char]2)`r$([char]1)" +
                    "rs geveze.rai H`r$([char]2)$([char]2)$([char]2)$([char]5)$('z' * 600)$([char]5)$([char]3)$([char]2)bitti`r") }
    # Halka dolunca: paket atilani soylemeli ve sayi dogru olmali. Her cercevede sira numarasi var,
    # iki yakalanan arasindaki bosluk bildirilen sayiya esit. ARP once cozulur, sayiyi bozmasin.
    @{ Ad = "yakaladolu"; Test = "";         Bellek = "512M"; Sure = 120; SahteDns = 18053; QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("kuyruk zaman asimi: boy 0 kayip 36", "kuyruk bos: []", "kuyruk bekliyor", "kuyruk cerceve geldi: dolu true kayip 36", "NOT:kayit yanlis", "cerceve atildi: halka doldu]", "rs +ag: bitti, cikis 0", "seri satiri: bitti", "NOT:bozuk cerceve", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $onceki = -1; $bekleyen = 0; $tutan = 0; $tutmayan = 0
           foreach ($m in [regex]::Matches($seri, "\[(\d+) cerceve atildi|53454c00([0-9a-f]{4})")) {
               if ($m.Groups[1].Success) { $bekleyen += [int]$m.Groups[1].Value; continue }
               $n = [Convert]::ToInt32($m.Groups[2].Value, 16)
               if ($onceki -ge 0) {
                   if ($n - $onceki - 1 -ne $bekleyen) { $tutmayan++ } elseif ($bekleyen) { $tutan++ }
               }
               $bekleyen = 0; $onceki = $n
           }
           if ($tutmayan) { "$tutmayan yerde bosluk bildirilen sayiya esit degil" }
           if (-not $tutan) { "dogrulanan atilma yok" }
           if ($onceki + $bekleyen -ne 399) { "son sira $onceki + sondaki atilan $bekleyen, 399 olmali" }
       }
       SeriGirdi = ("ping 10.0.2.2 1`r$([char]1)calistir +ag +yakala rs kuyruk.rai`r$("$([char]2)" * 4)ping 10.0.2.2 1`r$([char]1)" +
                    "calistir +yakala rs /bin/paket.rai 120 x`r$([char]2)$([char]2)calistir +ag rs sel.rai`r$("$([char]2)" * 6)ps`rbitti`r") }
    # DHCP: QEMU'nun alisilmadik alt agi; adres kodda sabit degil. Tarayici yeni alt aga uyar.
    @{ Ad = "dhcp";      Test = "";          Bellek = "512M"; Sure = 90; QemuEk = @("-netdev", "user,id=n0,net=192.168.76.0/24,dhcpstart=192.168.76.50,dns=192.168.76.3", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("dhcp oz sinama:", "Ag        : kart hazir", "Ag        : 192.168.76.50/24, gecit 192.168.76.2, dns 192.168.76.3 (DHCP, sunucu 192.168.76.2, 86400 s)", "  adres   : 192.168.76.50/24", "  dns     : 192.168.76.3`n", "  dhcp    : sunucu 192.168.76.2, kalan", "1 gitti, 1 geldi", "ag bilgi: 192.168.76.50,255.255.255.0,192.168.76.2,192.168.76.3", "ag bilgi: ag.bilgi: izin yok", "tara: ag.tara: yalnizca yerel ag taranir", "seri satiri: bitti", "NOT:10.0.2.15", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $m = [regex]::Match($seri, "kalan (\d+) s\r*\n  ARP     :")
           if (-not $m.Success -or [long]$m.Groups[1].Value -gt 86400 -or [long]$m.Groups[1].Value -lt 86000) { "dhcp kalan sure 86000-86400 olmali: $($m.Value)" }
           $s = [regex]::Match($seri, "gelen   : (\d+) cerceve, (\d+) bayt\r*\n  giden   : (\d+) cerceve, (\d+) bayt, (\d+) dustu")
           if (-not $s.Success) { "ag sayaclari yok" } else {
               $g = @(1..5 | ForEach-Object { [long]$s.Groups[$_].Value })
               if ($g[0] -lt 1 -or $g[2] -lt 1 -or $g[4] -ne 0 -or $g[1] -lt 42 * $g[0] -or $g[1] -gt 1600 * $g[0] -or $g[3] -lt 42 * $g[2] -or $g[3] -gt 1600 * $g[2]) { "ag sayaclari tutarsiz: $($g -join ',')" }
           }
       }
       SeriGirdi = ("ag`r$([char]1)ping 192.168.76.2 1`r$([char]1)rs +ag agbilgi.rai`r$([char]1)rs agbilgi.rai`r$([char]1)+tara tara 10.0.2.2 80-81`r$([char]1)bitti`r") }
    # Sahte sunucu (Lan-Baslat): once bozuk teklifler, sonra red, sonra bozuk onaylar, gecerli kira,
    # yenileme, cevapsiz yenileme ve kira sonu, yeniden kira. Sira seri gunlugunden denetlenir.
    @{ Ad = "dhcpsahte"; Test = "";          Bellek = "512M"; Sure = 180; SahteLan = $true; QemuEk = @("-netdev", "socket,id=n0,udp=127.0.0.1:18067,localaddr=127.0.0.1:18068", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("  dhcp    : sunucu 192.168.50.1, kalan", "1 gitti, 1 geldi", "PING 192.168.50.77: 56 bayt yuk`n  sira=1 zaman asimi`n--- 1 gitti, 0 geldi, %100 kayip`n", "ag bilgi: 192.168.50.20,255.255.255.0,192.168.50.1,192.168.50.9", "lan.test A 9.9.9.9", "Adres yok: DHCP cevabi bekleniyor", "  adres   : yok", "  dhcp    : adres araniyor", "  adres   : 192.168.50.40/24", "  gecit   : 0.0.0.0", "  dns     : 0.0.0.0`n  dhcp    : sunucu 192.168.50.1, kalan", "  ARP     : bos`n", "dns: sunucu bilinmiyor; ag bir dns vermedi", "adres cozulemedi", "seri satiri: bitti", "NOT:192.168.50.10/", "NOT:192.168.50.66", "NOT:Ag        : 127.", "NOT:/0,", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           $sira = "DHCP istegi reddedildi", "192.168.50.20/24, gecit 192.168.50.1, dns 192.168.50.9 (DHCP, sunucu 192.168.50.1, 20 s)", "192.168.50.20/24, gecit 192.168.50.1, dns 192.168.50.9 (DHCP yenilendi, sunucu 192.168.50.1, 20 s)", "adres birakildi: kira doldu", "DHCP cevabi yok, aranmaya devam", "192.168.50.30/24, gecit 192.168.50.1, dns 192.168.50.9 (DHCP, sunucu 192.168.50.1, 20 s)", "adres birakildi: sunucu reddetti", "192.168.50.40/24, gecit 0.0.0.0, dns 0.0.0.0 (DHCP, sunucu 192.168.50.1, 3600 s)"
           $k = 0
           foreach ($m in $sira) {
               $i = $seri.IndexOf($m, $k)
               if ($i -lt 0) { "sira bozuk, sonra gelmeli: $m" } else { $k = $i }
           }
           $yok = [regex]::Matches($seri, "DHCP cevabi yok").Count
           if ($yok -ne 1) { "DHCP cevabi yok $yok kez yazildi, 1 kez yazilmali" }
       }
       SeriGirdi = ("$([char]2)$([char]2)$([char]2)ag`r$([char]1)ping 192.168.50.1 1`r$([char]1)ping 192.168.50.77 1`r$([char]1)rs +ag agbilgi.rai`r$([char]1)+ag dns lan.test`r$([char]1)$("$([char]2)" * 15)ping 192.168.50.1 1`r$([char]1)ag`r$([char]1)$("$([char]2)" * 22)ag`r$([char]1)+ag dns lan.test`r$([char]1)ping 8.8.8.8 1`r$([char]1)bitti`r") }
    # Root: izin yalnizca oturumda verilir, parola yankilanmaz ve komuta dusmez, yanlis deneme ceza
    # alir, satir siniri asan parola tutmaz, cikinca izin yine verilemez. Her izin kapisi ayri sinanir.
    @{ Ad = "root";      Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Bekle = @("yetki oz sinama:", "cik: root oturumu yok", "cik x`nkullanim: cik`n", "root: parola yanlis", "Parola: ^C", "root oturumu acildi", "uyari: varsayilan parola", "root: oturum zaten acik", "raiden# ", "ROOTYAZI", "root oturumu kapandi", "kullanim: root", "seri satiri: bitti", "NOT:yanlisparola", "NOT:seri satiri: raiden", "NOT:seri satiri: DUSEN", "NOT:seri satiri: rai", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $red = [regex]::Matches($seri, "izin vermek root ister").Count
           if ($red -ne 7) { "izin reddi $red kez, 7 olmali" }
           $bos = [regex]::Matches($seri, "Parola: `n").Count
           if ($bos -ne 5) { "parola satiri $bos kez bos, 5 olmali: yankilanmis olabilir" }
           if (([regex]::Matches($seri, "root: parola yanlis")).Count -ne 4) { "yanlis parola bildirimi 4 kez olmali" }
           $yazi = ([regex]::Matches($seri, "(?m)^ROOTYAZI$")).Count
           if ($yazi -ne 3) { "giristen sonra ceza sifirlanmadi: ROOTYAZI $yazi kez, 3 olmali" }
           if ($seri -cmatch "(?m)^KACAK$") { "izinsiz yazma gerceklesti" }
           $once = $seri.IndexOf("root oturumu acildi"); $sonra = $seri.IndexOf("root oturumu kapandi")
           if ($once -lt 0 -or $sonra -lt $once) { "oturum sirasi bozuk" }
           elseif ($seri.IndexOf("ROOTYAZI", $sonra) -lt 0) { "root kapaninca izinsiz okuma calismadi" }
           if ($seri.IndexOf("raiden# ") -lt $once) { "root istemi oturumdan once" }
           if ($sonra -ge 0 -and $seri.IndexOf("raiden# ", $sonra) -ge 0) { "root kapaninca istem degismedi" }
       }
       SeriGirdi = ("+yaz yaz /veri/kacak KACAK`r$([char]1)calistir +ag selam`r$([char]1)calistir +oldur oldur 99999`r$([char]1)rs +yaz agbilgi.rai`r$([char]1)+yaz include fs`r$([char]1)cik`r$([char]1)cik x`r$([char]1)root x`r$([char]1)" +
                    "root`ryanlisparola`rDUSEN`r$([char]1)root`r$([char]4)rai$([char]3)$([char]1)" +
                    "root`r$([char]5)raiden$('x' * 600)$([char]5)`r$([char]1)root`rucuncu`r$([char]2)DUSEN`r$([char]1)" +
                    "root`rraiX$([char]8)den`r$([char]1)root`r$([char]1)+yaz yaz /veri/kok ROOTYAZI`r$([char]1)cat /veri/kok`r$([char]1)cik`r$([char]1)" +
                    "cat /veri/kok`r$([char]1)+yaz yaz /veri/kacak KACAK`r$([char]1)+tara tara 10.0.2.2 1-2`r$([char]1)cat /veri/kacak`r$([char]1)root`rsifirlandi`r$([char]2)$([char]2)cat /veri/kok`r$([char]1)$([char]1)bitti`r") }
    # Ozel parola tam satir siniri boyunda: derlenen ozet kullanilir, varsayilan tutmaz, uyari cikmaz.
    # Turkce harf ve uzun anahtar iki yanda ayni olmali (build.ps1'deki .NET, cekirdekteki PBKDF2).
    # Sinirdan bir fazla yazan, parolanin dogru basini yazmis olsa da giremez.
    @{ Ad = "rootozel";  Test = "";          Bellek = "512M"; Sure = 60; GirisYok = $true; RootParola = "k$([char]0x131)z$([char]0x131)l kuvars$('x' * 500)"
       Bekle = @("root oturumu acildi", "OZELYAZI", "seri satiri: bitti", "NOT:uyari: varsayilan", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log"))
           if (([regex]::Matches($seri, "root: parola yanlis")).Count -ne 2) { "varsayilan ve sinir asan parola reddedilmeli" }
       }
       SeriGirdi = ("root`rraiden`r$([char]1)root`r$([char]5)k$([char]0x131)z$([char]0x131)l kuvars$('x' * 501)$([char]5)`r$([char]1)root`r$([char]5)k$([char]0x131)z$([char]0x131)l kuvars$('x' * 500)$([char]5)`r$([char]1)+yaz yaz /veri/o OZELYAZI`r$([char]1)cat /veri/o`r$([char]1)bitti`r") }
    # ScarletQuartz: zayifyap.rai'nin ekledigi her acik tam yerinde bulunmali, yakin benzerler sessiz
    # kalmali. Bulgu listesi kume olarak karsilastirilir: eksik de fazla da hatadir. Dosya icerigi
    # terminale gitmez; root disinda arac acilmaz; /bin ve /prog tarandiginda arac dusmez.
    @{ Ad = "scarlet";   Test = "";          Bellek = "512M"; Sure = 420; GirisYok = $true
       Bekle = @("scarletquartz: root ister: once root yazin", "kotu onaltilik reddedildi: abc", "kotu onaltilik reddedildi: zz", "kotu onaltilik reddedildi: 0g", "zayif dosyalar yazildi", "kacisli ad reddedildi", "sekmeli ad reddedildi", "satirli ad reddedildi", "NOT: ad yazildi", "kullanim: scarletquartz [yol]", "scarletquartz: /yok: boyle bir yol yok", "Taranacak yol: ", "bilinen kaliplarla bulgu yok", "seri satiri: bitti", "NOT:SQ-K04", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $bolum = { param($komut)
               $i = $seri.IndexOf("raiden# $komut`n")
               if ($i -lt 0) { return $null }
               $j = $seri.IndexOf("raiden", $i + 8)
               if ($j -lt 0) { return $null }
               $seri.Substring($i, $j - $i)
           }
           $bul = { param($metin)
               foreach ($m in [regex]::Matches($metin, '(?m)^(\[[A-Z]+\] SQ-[A-Z0-9]+ .+)$(\n  yer: (.+)$)?')) { "$($m.Groups[1].Value) | $($m.Groups[3].Value)" }
           }
           $tum = & $bolum "scarletquartz /veri/zayif"
           if (-not $tum) { "tam tarama bolumu yok"; return }
           $beklenen = @(
               "[YUKSEK] SQ-G01 /veri/zayif/anahtar.pem | satir 2",
               "[YUKSEK] SQ-G03 /veri/zayif/ayar.rai | satir 2, satir 3, satir 15",
               "[YUKSEK] SQ-G02 /veri/zayif/ayar.rai | satir 4",
               "[DUSUK] SQ-R02 /veri/zayif/ayar.rai | satir 14",
               "[YUKSEK] SQ-G03 /veri/zayif/sizinti.json | satir 1",
               "[ORTA] SQ-M01 /veri/zayif/kacis.txt | satir 2",
               "[ORTA] SQ-M02 /veri/zayif/bidi.rai | satir 2, satir 3, satir 4, satir 5",
               "[DUSUK] SQ-R01 /veri/zayif/girdi.rai | satir 2, satir 3, satir 8, satir 10",
               "[YUKSEK] SQ-G03 /veri/zayif/cok.txt | satir 1, satir 2, satir 3, satir 4, satir 5 (+2 benzer)",
               "[YUKSEK] SQ-G03 /veri/zayif/sinir.txt | satir 1",
               "[BILGI] SQ-K01 /veri/zayif/buyuk.txt | ",
               "[YUKSEK] SQ-E03 /veri/zayif/e_sinir | ",
               "[YUKSEK] SQ-E03 /veri/zayif/e_veri | ",
               "[YUKSEK] SQ-E01 /veri/zayif/e_rwx | segment 0",
               "[YUKSEK] SQ-E01 /veri/zayif/e_ikinci | segment 1",
               "[ORTA] SQ-E05 /veri/zayif/e_yigin | segment 1",
               "[YUKSEK] SQ-E04 /veri/zayif/e_tasma | segment 0",
               "[YUKSEK] SQ-E04 /veri/zayif/e_ofs | segment 0",
               "[YUKSEK] SQ-E04 /veri/zayif/e_dev | segment 0",
               "[YUKSEK] SQ-E04 /veri/zayif/e_toplam | segment 0",
               "[YUKSEK] SQ-E04 /veri/zayif/e_boy | segment 0",
               "[YUKSEK] SQ-E04 /veri/zayif/e_eksi | segment 0",
               "[YUKSEK] SQ-E03 /veri/zayif/e_eksi | ",
               "[ORTA] SQ-E07 /veri/zayif/e_kisa | baslik kisa",
               "[ORTA] SQ-E07 /veri/zayif/e_adim | program basligi boyu ya da sayisi",
               "[ORTA] SQ-E07 /veri/zayif/e_kesik | program basliklari dosya disinda",
               "[ORTA] SQ-E07 /veri/zayif/e_ph | program basliklari dosya disinda",
               "[ORTA] SQ-E07 /veri/zayif/e_cok | program basligi boyu ya da sayisi",
               "[BILGI] SQ-K02 /veri/zayif/e_32 | ",
               "[BILGI] SQ-K02 /veri/zayif/e_buyukuc | ",
               "[ORTA] SQ-E06 /veri/zayif/e_gets | gets",
               "[YUKSEK] SQ-G03 /veri/zayif/e_gizli | ikili dizge",
               "[YUKSEK] SQ-G03 /veri/zayif/dizgeli.bin | ikili dizge",
               "[BILGI] SQ-B01 /veri/zayif/sirali256.bin | ",
               "[BILGI] SQ-B01 /veri/zayif/e_paket | ",
               "[YUKSEK] SQ-G02 /veri/zayif/bulut.txt | satir 1",
               "[YUKSEK] SQ-G03 /veri/zayif/buyukharf.txt | satir 1, satir 2",
               "[YUKSEK] SQ-G03 /veri/zayif/derin/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/gorunur.txt | satir 1",
               "[BILGI] SQ-K03 /veri/zayif/derin/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/a/alt | ")
           $gercek = @(& $bul $tum)
           foreach ($s in $beklenen) { if ($gercek -cnotcontains $s) { "eksik bulgu: $s" } }
           foreach ($s in $gercek) { if ($beklenen -cnotcontains $s) { "fazla bulgu: $s" } }
           if ($tum -cnotmatch "ozet: 48 dosya, 2 atlandi; 31 yuksek, 12 orta, 5 dusuk, 6 bilgi") { "ozet tutmuyor" }
           if ($tum -cnotmatch "kapsam: yalniz okuma") { "kapsam yazilmadi" }
           if ($tum.Contains([string][char]27) -or $tum.Contains([string][char]0x202E)) { "denetim karakteri terminale gitti" }
           foreach ($g in @("gizli1", "abc'", "qzdene", "qzx1", "qzb1", "QZXWVU")) { if ($tum.Contains($g)) { "gizli deger yazildi: $g" } }
           # Derece sirasi: yuksek once, bilgi son.
           $sira = @{ YUKSEK = 0; ORTA = 1; DUSUK = 2; BILGI = 3 }; $once = 0
           foreach ($s in $gercek) { $d = $sira[$s.Substring(1, $s.IndexOf("]") - 1)]; if ($d -lt $once) { "derece sirasi bozuk: $s" }; $once = $d }
           $tek = & $bolum "scarletquartz /veri/zayif/ayar.rai"
           if (-not $tek -or @(& $bul $tek).Count -ne 3 -or $tek -cnotmatch "ozet: 1 dosya, 0 atlandi; 4 yuksek, 0 orta, 1 dusuk, 0 bilgi") { "tek dosya taramasi yanlis" }
           $sor = $seri.IndexOf("Taranacak yol: ")
           if ($sor -lt 0 -or $seri.IndexOf("/veri/zayif/temiz.rai okunuyor", $sor) -lt 0) { "sorulan yol taranmadi" }
           # Bos yol: yol yok hatasi degil kullanim yazilir.
           $bos = $seri.IndexOf("Taranacak yol: ", $sor + 1)
           $bos_son = if ($bos -ge 0) { $seri.IndexOf("raiden#", $bos) } else { -1 }
           if ($bos_son -lt 0 -or $seri.Substring($bos, $bos_son - $bos) -cnotmatch 'kullanim: scarletquartz \[yol\]') { "bos yol kullanim yazmadi" }
           $yazi = [regex]::Matches($seri, "scarletquartz: root ister").Count
           if ($yazi -ne 2) { "root disinda red $yazi kez, 2 olmali" }
           # Oz tarama: sistemin kendi araclarinda ve programlarinda yuksek ya da orta bulgu olmamali.
           $b = & $bolum "scarletquartz /bin"
           if (-not $b -or $b -cnotmatch "ozet: \d+ dosya, 0 atlandi; 0 yuksek, 0 orta") { "/bin oz taramasi temiz degil" }
           $b = & $bolum "scarletquartz /prog"
           if (-not $b -or $b -cnotmatch "bilinen kaliplarla bulgu yok" -or $b -cnotmatch "ozet: 45 dosya, 0 atlandi; 0 yuksek, 0 orta, 0 dusuk, 0 bilgi") { "/prog oz taramasi temiz degil" }
           # Cikis kodu: bulgu 1, kullanim ve yol hatasi 2, temiz 0. Tarama sirasi ps listesinde.
           if ($seri -cnotmatch "rs: bitti, cikis 1\n\s*\d+\s+rs: bitti, cikis 1\n\s*\d+\s+rs: bitti, cikis 2\n\s*\d+\s+rs: bitti, cikis 2\n\s*\d+\s+rs: bitti, cikis 0\n") { "cikis kodlari yanlis" }
           # Terminalden gelen yol da yon karakterini tasiyamaz.
           if ($seri.Contains("/yok.x: boyle bir yol yok") -eq $false) { "yoldaki yon karakteri temizlenmedi" }
           if ($seri.Contains([string][char]0x202E + "x: boyle")) { "yon karakteri terminale gitti" }
           # Yol basinda / olmadan, cift / ve sonda / ile de yazilabilir; arguman ve istem ayni duzeltilir.
           $g = & $bolum "scarletquartz veri//zayif/ayar.rai/"
           if (-not $g -or $g -cnotmatch "katman 1: /veri/zayif/ayar\.rai okunuyor" -or $g -cnotmatch "ozet: 1 dosya, 0 atlandi; 4 yuksek, 0 orta, 1 dusuk, 0 bilgi") { "argumandaki yol duzeltilmedi" }
           $n = [regex]::Matches($seri, "katman 1: /veri/zayif/temiz\.rai okunuyor").Count
           if ($n -ne 2) { "istemdeki yol duzeltilmedi: $n tarama" }
           $g = & $bolum "scarletquartz .."
           if (-not $g -or $g -cnotmatch "scarletquartz: /\.\.: gecersiz yol; tam yol yazin, ornek /disk") { "gecersiz yol iletisi yok" }
       }
       SeriGirdi = ("scarletquartz /veri`r$([char]1)root`rraiden`r$([char]1)rs +yaz zayifyap.rai`r$([char]1)" +
                    "scarletquartz /veri/zayif`r$([char]1)scarletquartz /veri/zayif/ayar.rai`r$([char]1)scarletquartz /yok`r$([char]1)scarletquartz a b`r$([char]1)" +
                    "scarletquartz`r$([char]2)/veri/zayif/temiz.rai`r$([char]1)ps`r$([char]1)scarletquartz`r$([char]2)`r$([char]1)scarletquartz /yok$([char]0x202E)x`r$([char]1)" +
                    "scarletquartz veri//zayif/ayar.rai/`r$([char]1)scarletquartz`r$([char]2) veri/zayif/temiz.rai/`r$([char]1)scarletquartz ..`r$([char]1)hexdump /veri/zayif/ham`r$([char]1)" +
                    "scarletquartz /bin`r$([char]1)scarletquartz /prog`r$([char]1)cik`r$([char]1)scarletquartz /veri`r$([char]1)bitti`r") }
    # ScarletQuartz katman 2: calistirilabilenler izinsiz alt surecte ornek girdilerle denenir.
    # Hedefler bilerek aciklidir: zayif_hedef yigin tasmasi ve kilitlenme, sinahedef.rai kilitlenme
    # ve yakalanmamis hata. Tohum sabit: ayni imaj ayni raporu verir; RIP derlemeye bagli, maskelenir.
    @{ Ad = "scarlet2";  Test = "";          Bellek = "512M"; Sure = 600
       Bekle = @("scarletquartz: katman 2 +sina ister: +sina scarletquartz --sina <yol>", "katman 2: /prog/zayif_hedef sinaniyor, 80 deneme",
                 "katman 2: /betik/sinahedef.rai sinaniyor, 60 deneme", "katman 2: /prog/sina_kenar sinaniyor, 200 deneme", "katman 2: 8 hedef, 8 deneme", "NOT:Sayfa hatasi", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $bolum = { param($komut)
               $i = $seri.IndexOf("raiden# $komut`n")
               if ($i -lt 0) { return $null }
               $j = $seri.IndexOf("raiden", $i + 8)
               if ($j -lt 0) { return $null }
               $seri.Substring($i, $j - $i)
           }
           $bul = { param($metin)
               # Programin kendi adresleri derlemeye bagli, maskelenir; girdiden gelen RIP kalir.
               foreach ($m in [regex]::Matches($metin, '(?m)^(\[[A-Z]+\] SQ-[A-Z0-9]+ .+)$(\n  yer: (.+)$)?')) { ("$($m.Groups[1].Value) | $($m.Groups[3].Value)") -replace 'RIP 0x4[0-9a-f]{5};', 'RIP X;' }
           }
           $karsilastir = { param($ad, $metin, $beklenen, $ozet)
               if (-not $metin) { "$ad bolumu yok"; return }
               $gercek = @(& $bul $metin)
               foreach ($s in $beklenen) { if ($gercek -cnotcontains $s) { "$ad eksik bulgu: $s" } }
               foreach ($s in $gercek) { if ($beklenen -cnotcontains $s) { "$ad fazla bulgu: $s" } }
               if (-not $metin.Contains($ozet)) { "$ad ozet tutmuyor" }
           }
           $kul = [regex]::Matches($seri, "kullanim: scarletquartz \[yol\] \| \+sina scarletquartz --sina <yol> \[deneme 1-1000\]").Count
           if ($kul -ne 4) { "kullanim $kul kez, 4 olmali" }
           # Yigin tasmasi: 32 baytlik tampona "uzun:" yiginla yazilir, donus adresi girdinin baytlari olur.
           # TCG kanonik olmayan donus adresini RIP'e yazip #GP verir; gercek islemci (WHPX) #GP'yi ret
           # komutunda verir, RIP programin icinde kalir ve yukaridaki gibi X'e indirgenir.
           $gp_rip = if ($env:RAIDEN_HIZLANDIRICI -eq "whpx") { "X" } else { "0x757a753a6e757a75" }
           & $karsilastir "zayif_hedef" (& $bolum "+sina scarletquartz --sina /prog/zayif_hedef 80") @(
               ('[YUKSEK] SQ-F01 /prog/zayif_hedef | deneme 62: #PF RIP X; girdi "uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:...", deneme 65: #GP RIP ' + $gp_rip + '; girdi "uzun:uzu?:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:uzun:...", arg "{"'),
               '[ORTA] SQ-F02 /prog/zayif_hedef | deneme 10: 2000 ms; girdi "bekle\n"') "ozet: 1 dosya, 0 atlandi; 2 yuksek, 1 orta, 0 dusuk, 0 bilgi`nkapsam: okuma, bilinen kaliplar ve 80 ornek girdi;"
           & $karsilastir "sinahedef" (& $bolum "+sina scarletquartz --sina /betik/sinahedef.rai 60") @(
               '[ORTA] SQ-F02 /betik/sinahedef.rai | deneme 8: 2000 ms; girdi "dongu\n"',
               '[DUSUK] SQ-F03 /betik/sinahedef.rai | deneme 7: cikis 1; girdi "cik\n"') "ozet: 1 dosya, 0 atlandi; 0 yuksek, 1 orta, 1 dusuk, 0 bilgi"
           # sina_kenar: dort sinir tetigi, fuzzer'in dort ic kararini gozlemlenebilir kilar.
           # Bos girdi ilk denemede kilitlenir: katman 2 once bos girdiyi dener (deneme 1). Gorunmez
           # bayt (GENEL_SOZLUK "\u{0}") cok_A ile coker; onizleme o bayti '?' yapar -> rapora
           # kacis bayt1 sizmaz. Uzun ISARET sozcugu sozluge yalniz boy siniri (32) kalkinca girer,
           # toplam>1300 yalniz girdi kesimi (1300) kalkinca olur: ikisi de temiz kosuda cok_B/cok_C
           # uretmez, yani asagidaki iki bulgudan fazlasi cikmamali.
           & $karsilastir "sina_kenar" (& $bolum "+sina scarletquartz --sina /prog/sina_kenar 200") @(
               '[YUKSEK] SQ-F01 /prog/sina_kenar | deneme 44: #PF RIP X; girdi "?\n"',
               '[ORTA] SQ-F02 /prog/sina_kenar | deneme 1: 2000 ms; girdi ""') "ozet: 1 dosya, 0 atlandi; 1 yuksek, 1 orta, 0 dusuk, 0 bilgi"
           # En cok 8 hedef; kalanlar sinanmadi diye raporlanir. Katman 1 bulgulari (SQ-R01) da yerinde.
           $bin = @("[DUSUK] SQ-R01 /bin/duzenle.rai | satir 99", "[DUSUK] SQ-R01 /bin/mkdir.rai | satir 7", "[DUSUK] SQ-R01 /bin/rm.rai | satir 7", "[DUSUK] SQ-R01 /bin/yaz.rai | satir 12")
           foreach ($a in @("http", "ls", "midas", "mkdir", "paket", "rm", "scarletquartz", "sha256", "strings", "tara", "yaz")) { $bin += "[BILGI] SQ-K05 /bin/$a.rai | " }
           & $karsilastir "/bin" (& $bolum "+sina scarletquartz --sina /bin 1") $bin "ozet: 19 dosya, 0 atlandi; 0 yuksek, 0 orta, 4 dusuk, 11 bilgi`nkapsam: okuma, bilinen kaliplar ve 8 ornek girdi;"
           # Sinama oturumu denetim kaydinda tek satir; hedeflerin cokmesi kayda girmez.
           # Zaman asimi veren her deneme bir kez daha kosulup dogrulanir; o kosular da denetime girer.
           if ($seri -cnotmatch "sinama surec \d+ \(rs\) yol /prog/zayif_hedef x81, son") { "denetimde zayif_hedef x81 yok" }
           if ($seri -cnotmatch "sinama surec \d+ \(rs\) yol /betik/sinahedef.rai x62, son") { "denetimde sinahedef x62 yok" }
           if ($seri -cnotmatch "sinama surec \d+ \(rs\) yol /prog/sina_kenar x203, son") { "denetimde sina_kenar x203 yok" }
           if ($seri -cmatch "(?m)^#\d+ .*(cokme|cagri-reddi)") { "hedefin cokmesi ya da reddi kayda girdi" }
           # Hedefin ciktisi terminale gitmez (sinahedef "arg: [" ve "yetenek: [" yazar).
           if ($seri -match '(?m)^(yetenek|arg): \[') { "hedefin ciktisi terminale gitti" }
       }
       # sina_kenar koşusu gerçek koşulardan önce: ardından gelen zayif+sinahedef+bin çocukları onun
       # #PF ile çöken alt süreçlerini ps penceresinden siler (yoksa ps'te "Sayfa hatasi" görünür).
       SeriGirdi = (@("scarletquartz --sina /prog/zayif_hedef", "+sina scarletquartz --sina", "+sina scarletquartz --sina /prog/zayif_hedef 0",
                      "+sina scarletquartz --sina /prog/zayif_hedef abc", "+sina scarletquartz --sina /prog/zayif_hedef 1001",
                      "+sina scarletquartz --sina /prog/sina_kenar 200",
                      "+sina scarletquartz --sina /prog/zayif_hedef 80", "+sina scarletquartz --sina /betik/sinahedef.rai 60",
                      "+sina scarletquartz --sina /bin 1", "ps", "denetim") -join "`r$([char]1)") + "`r$([char]1)bitti`r" }
    # SYS_SINA: hedef izinsiz, sessiz, girdisi verilen alt surec; olduren bekleyenin hedefi de olur.
    # Hedefin cikisi, cokmesi ve reddi terminale ve denetim kaydina gitmez; sinamanin kendisi gider.
    @{ Ad = "sina";      Test = "";          Bellek = "512M"; Sure = 180
       Bekle = @("sina_sinama: tamam", "sina_sinama: bitti, cikis 0", "sina_sinama +yaz +sina: bitti, cikis 0", "sina_sinama +sina: bitti, cikis 0", "rs (sinanan) (toplanacak): calisiyor", "sina_sinama +sina: olduruldu", "rs (sinanan): olduruldu",
                 "yetenek: sina", "bas: bitti 0 7", "cikti: girdi: x|arg: [a b]|arg: [c]|yetenek: []|", "cokme: coktu 14 true true", "zaman: zaman", "bos arg: yetenek: []",
                 "sure 0: sys.sina: /betik/sinahedef.rai: gecersiz deger", "sure 10001: sys.sina: kullanim: sys.sina(yol, girdi, ms[, argumanlar])", "sure 1.5: sys.sina: kullanim:", "sure 100: sys.sina: kullanim:","yol: sys.sina: /yok.rai: dosya yok", "arg: sys.sina: kullanim:", "sinayap bitti",
                 "izin vermek root ister", "kullanim: bekle <ms: en cok 60000> [ad]", "bekle 100 sina_sinama fazla`nkullanim: bekle <ms", "seri satiri: bitti", "NOT:(rodata_yaz)", "NOT:girdi: bir", "NOT:satir 99", "NOT:bilinmeyen", "NOT:sure kabul edildi")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           # bekle <ms> <ad>: calisan surec icin sure dolunca bir kez uyarir; bitmis ya da hic olmayan surec icin sessizdir.
           $bitmedi = [regex]::Matches($seri, "raiden# bekle 300 sina_sinama`nbekle: surec henuz bitmedi`n").Count
           if ($bitmedi -ne 1 -or [regex]::Matches($seri, "bekle: surec henuz bitmedi").Count -ne 1) { "bekle zaman asimi yalniz bekle 300'de 1 kez yazilmali" }
           # bekle 3000 gercekten bekler: iki saat ciktisi arasi 2-10 sn.
           $m = [regex]::Match($seri, "saat: \d+-\d+-\d+ (\d+):(\d+):(\d+)`n[^`n]*bekle 3000`n[^`n]*saat`nsaat: \d+-\d+-\d+ (\d+):(\d+):(\d+)`n")
           if (-not $m.Success) { "bekle 3000 cevresinde saat ciktisi yok" } else {
               $g = $m.Groups; $fark = ((([int]$g[4].Value * 3600 + [int]$g[5].Value * 60 + [int]$g[6].Value) - ([int]$g[1].Value * 3600 + [int]$g[2].Value * 60 + [int]$g[3].Value)) + 86400) % 86400
               if ($fark -lt 2 -or $fark -gt 10) { "bekle 3000 $fark sn surdu, 2-10 olmali" }
           }
           $i = $seri.IndexOf("raiden# denetim`n")
           if ($i -lt 0) { "denetim listesi yok"; return }
           $j = $seri.IndexOf("raiden", $i + 8); if ($j -lt 0) { $j = $seri.Length }
           $gelen = @(foreach ($m in [regex]::Matches($seri.Substring($i, $j - $i), '(?m)^#\d+ \d+\.\d{3} s (.+)$')) {
               $s = $m.Groups[1].Value -replace 'surec [1-9]\d*', 'surec N' -replace 'son \d+\.\d{3} s', 'son T'
               if ($s -cmatch 'sina|cokme|\(rs\)|rodata') { $s }
           })
           $beklenen = @(
               "cagri-reddi surec N (sina_sinama) cagri 32 x2, son T",
               "sinama surec N (sina_sinama) yol /betik/sinahedef.rai x7, son T",
               "sinama surec N (sina_sinama) yol /prog/rodata_yaz",
               "sinama surec N (sina_sinama) yol /prog/sina_sinama",
               "sinama surec N (sina_sinama) yol /betik/sinahedef.rai x40, son T",
               "sinama surec N (sina_sinama) yol /betik/sinahedef.rai",
               "sinama surec N (sina_sinama) yol /betik/sinahedef.rai",
               "sinama surec N (rs) yol /betik/sinahedef.rai",
               "sinama surec N (rs) yol /prog/rodata_yaz",
               "sinama surec N (rs) yol /betik/sinahedef.rai x2, son T",
               "yetki-reddi surec N (kabuk) istenen +sina+denetim")
           if (($gelen -join "|") -cne ($beklenen -join "|")) { "denetim: beklenen [$($beklenen -join ' | ')] gelen [$($gelen -join ' | ')]" }
       }
       SeriGirdi = (("calistir sina_sinama izinsiz", "bekle 3000", "ps", "calistir +sina +yaz sina_sinama", "bekle 50000 sina_sinama", "bekle 50000 sina_sinama", "ps",
                     "calistir +sina sina_sinama bekle", "bekle 2000", "oldur rs", "bekle 1000", "ps",
                     "calistir +sina sina_sinama bekle", "bekle 2000", "ps", "bekle 300 sina_sinama", "bekle 70000 sina_sinama", "oldur sina_sinama", "bekle 1000 sina_sinama", "ps",
                     "bekle 100 sina_sinama fazla", "saat", "bekle 3000", "saat", "rs +sina sinayap.rai", "cik", "calistir +sina +denetim sina_sinama izinsiz", "root`rraiden", "denetim") -join "`r$([char]1)") + "`r$([char]1)bitti`r" }
    @{ Ad = "denetim";   Test = "";          Bellek = "512M"; Sure = 240; GirisYok = $true
       Bekle = @("denetim oz sinama:", "kullanim: denetim", "denetim: root ister: once root yazin", "denetimyap bitti: kucuk", "denetimyap bitti: bin", "denetimyap bitti: sel", "seri satiri: bitti", "NOT:yazildi: ", "NOT:hata: ")
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $parcalar = @(); $i = 0
           while (($i = $seri.IndexOf("raiden# denetim`n", $i)) -ge 0) {
               $j = $seri.IndexOf("raiden", $i + 8); if ($j -lt 0) { $j = $seri.Length }
               $parcalar += ,$seri.Substring($i, $j - $i); $i = $j
           }
           if ($parcalar.Count -ne 2) { "root denetim listesi $($parcalar.Count) kez, 2 olmali"; return }
           $duz = { param($p) foreach ($m in [regex]::Matches($p, '(?m)^#\d+ \d+\.\d{3} s (.+)$')) { $m.Groups[1].Value -replace 'surec [1-9]\d*', 'surec N' -replace 'son \d+\.\d{3} s', 'son T' -replace 'RIP \S+', 'RIP X' } }
           $cagri = { param($no, $ek) "cagri-reddi surec N (izin_sinama) cagri $no$ek" }
           $beklenen = @(
               "yetki-reddi surec N (kabuk) istenen denetim",
               "yetki-reddi surec N (kabuk) istenen +ag+yaz",
               "yetki-reddi surec N (kabuk) istenen +ag+tara+yaz+yakala+sina+denetim+ekran+dinle+kar...",
               "yetki-reddi surec N (kabuk) istenen scarletquartz",
               "root-yanlis surec N (root) kaynak seri",
               "root-yanlis surec N (root) kaynak seri",
               "root-yanlis surec N (root) kaynak seri satir siniri asildi",
               "root-giris surec N (root) kaynak seri",
               "dosya-reddi surec N (rs) cagri 13 yol /veri/hedef x50, son T",
               "dosya-reddi surec N (rs) cagri 13 yol /veri/?[31m???x",
               "dosya-reddi surec N (rs) cagri 13 yol /veri/$('u' * 42)...",
               "dosya-reddi surec N (rs) cagri 13 yol /bin/ls.rai",
               "dosya-reddi surec N (rs) cagri 13 yol /bin/ls.rai",
               (& $cagri 6 " x2, son T"), (& $cagri 7 ""), (& $cagri 8 ""), (& $cagri 9 ""),
               (& $cagri 25 " x2, son T"), (& $cagri 26 ""), (& $cagri 27 ""), (& $cagri 28 ""), (& $cagri 31 ""),
               (& $cagri 10 " x2, son T"), (& $cagri 21 ""), (& $cagri 22 " x2, son T"), (& $cagri 23 ""), (& $cagri 54 ""),
               "cagri-reddi surec N (dosya_sinama) cagri 15",
               "dosya-reddi surec N (dosya_sinama) cagri 13 yol /veri/izinsiz x2, son T",
               "dosya-reddi surec N (dosya_sinama) cagri 13 yol bozuk",
               "dosya-reddi surec N (dosya_sinama) cagri 17 yol /veri",
               "dosya-reddi surec N (dosya_sinama) cagri 18 yol /veri/izinsiz",
               "dosya-reddi surec N (dosya_sinama) cagri 41 yol /veri/izinsiz",
               "dosya-reddi surec N (dosya_sinama) cagri 42 yol /veri/izinsiz",
               "dosya-reddi surec N (dosya_sinama) cagri 13 yol okunamadi",
               "dosya-reddi surec N (dosya_sinama) cagri 17 yol okunamadi",
               "dosya-reddi surec N (dosya_sinama) cagri 13 yol /betik/sayilar.rai",
               "cokme surec N (rodata_yaz) Sayfa hatasi (#PF) RIP X",
               "root-cikis surec N (cik)",
               "yetki-reddi surec N (kabuk) istenen denetim",
               "root-giris surec N (root) kaynak seri")
           $gercek = @(& $duz $parcalar[0])
           $n = [Math]::Max($beklenen.Count, $gercek.Count)
           for ($k = 0; $k -lt $n; $k++) { if ($beklenen[$k] -cne $gercek[$k]) { "satir $($k + 1): beklenen [$($beklenen[$k])] gelen [$($gercek[$k])]"; break } }
           if ($parcalar[0] -cnotmatch "denetim kaydi: 41 satir, 0 kayip \(halka 128\)") { "ilk liste basligi yanlis" }
           $siralar = @([regex]::Matches($parcalar[0], '(?m)^#(\d+) ') | ForEach-Object { [int]$_.Groups[1].Value })
           if (($siralar -join ",") -cne ((1..41) -join ",")) { "sira numaralari yanlis: $($siralar -join ',')" }
           # Ayni surecte arka arkaya: ayni kimlik. Farkli kosu: farkli kimlik, bu yuzden birlesmedi.
           $rs = @([regex]::Matches($parcalar[0], '(?m)dosya-reddi surec (\d+) \(rs\)') | ForEach-Object { $_.Groups[1].Value })
           if ($rs.Count -ne 5 -or ($rs[0..3] | Select-Object -Unique).Count -ne 1 -or $rs[3] -eq $rs[4]) { "rs kimlikleri yanlis: $($rs -join ',')" }
           # Cokme satirindaki RIP cekirdegin cokme yazisindakiyle ayni.
           $rip = [regex]::Match($seri, '\(rodata_yaz\): Sayfa hatasi \(#PF\), RIP (0x[0-9A-Fa-f]+)')
           if (-not $rip.Success -or $parcalar[0] -cnotmatch "cokme surec \d+ \(rodata_yaz\) Sayfa hatasi \(#PF\) RIP $($rip.Groups[1].Value)`n") { "cokme RIP kayda dogru girmedi" }
           # Halka doner: 200 farkli yoldan sonra en eski 113 satir gider, kayip sayilir.
           $ikinci = $parcalar[1]
           if ($ikinci -cnotmatch "denetim kaydi: 241 satir, 113 kayip \(halka 128\)") { "ikinci liste basligi yanlis" }
           $satirlar = @([regex]::Matches($ikinci, '(?m)^#\d+ .+$') | ForEach-Object { $_.Value })
           if ($satirlar.Count -ne 128) { "ikinci listede $($satirlar.Count) satir, 128 olmali" }
           elseif ($satirlar[0] -cnotmatch '^#114 .+ yol /veri/s72$' -or $satirlar[127] -cnotmatch '^#241 .+ yol /veri/s199$') { "halka sinirlari yanlis: $($satirlar[0]) / $($satirlar[127])" }
           foreach ($p in $parcalar) { if ($p.Contains([string][char]27) -or $p.Contains([string][char]0x202E)) { "denetim karakteri terminale gitti" } }
       }
       SeriGirdi = ("denetim`r$([char]1)calistir +ag +yaz rodata_yaz`r$([char]1)calistir +ag +tara +yaz +yakala +sina +denetim +ekran +dinle +kart +oldur +oturum rodata_yaz`r$([char]1)scarletquartz /veri`r$([char]1)" +
                    "root`rkotu1`r$([char]1)root`rkotu2`r$([char]1)root`r$('x' * 600)`r$([char]1)root`rraiden`r$([char]1)denetim fazla`r$([char]1)" +
                    "rs denetimyap.rai kucuk`r$([char]1)rs +yaz denetimyap.rai bin`r$([char]1)" +
                    "calistir izin_sinama yok`r$([char]1)$([char]2)calistir dosya_sinama`r$([char]1)$([char]2)calistir rodata_yaz`r$([char]1)$([char]2)" +
                    "cik`r$([char]1)denetim`r$([char]1)root`rraiden`r$([char]1)denetim`r$([char]1)" +
                    "rs denetimyap.rai sel`r$([char]1)denetim`r$([char]1)bitti`r") }
    # virtio-blk. Imzali disk yazma sinamasindan gecer; yazilanlar ayrica ev sahibinde, imaj dosyasindan
    # dogrulanir (surucunun kendi okumasina guvenilmez). Imzasiz disk kullanicinindir: tek bayti degismemeli.
    @{ Ad = "disk";      Test = "";          Bellek = "512M"
       Hazirla = { $d = New-Object byte[] (1024 * 1024); $m = [Text.Encoding]::ASCII.GetBytes("RAIDEN-DISK-SINAMA"); [Array]::Copy($m, $d, $m.Length); [IO.File]::WriteAllBytes((Join-Path $kok "build\test\disk.img"), $d) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/disk.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : virtio-blk, 2048 sektor (1 MiB), MSI-X -> vektor 0x0000000000000051", "disk oz sinama: sinir denetimi, kesme, 20 sektor yaz/oku (DMA parcalari), son sektor, bosaltma, iki gorev ayni anda; dogru.", "Cekirdek bekliyor")
       BekleSonra = {
           $d = [IO.File]::ReadAllBytes((Join-Path $kok "build\test\disk.img"))
           foreach ($i in @(0, 1, 511, 512, 5000, 10239)) { $b = ($i * 31 + ($i -shr 9) + 0x5A) -band 255; if ($d[16 * 512 + $i] -ne $b) { "imajda desen yanlis: bayt $i" } }
           if ($d[$d.Length - 512] -ne 0xC0 -or $d[$d.Length - 1] -ne (0xC0 -bxor 255)) { "imajda son sektor yanlis" }
           if ($d[15 * 512] -ne 0 -or $d[36 * 512 + 512 * 2] -ne 0) { "sinama bolgesi disina yazilmis" }
       } }
    @{ Ad = "diskkul";   Test = "";          Bellek = "512M"
       Hazirla = { $d = New-Object byte[] (1024 * 1024); (New-Object Random 7).NextBytes($d); [IO.File]::WriteAllBytes((Join-Path $kok "build\test\disk2.img"), $d); $script:disk_ozet = (Get-FileHash (Join-Path $kok "build\test\disk2.img")).Hash }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/disk2.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("disk oz sinama: salt okuma sinamasi gecti (sinir denetimi, kesme); sinama imzasi yok, yazilmadi.", "Cekirdek bekliyor")
       BekleSonra = { if ((Get-FileHash (Join-Path $kok "build\test\disk2.img")).Hash -ne $script:disk_ozet) { "kullanici diski degisti" } } }
    @{ Ad = "diskro";    Test = "";          Bellek = "512M"
       Hazirla = { $d = New-Object byte[] (1024 * 1024); $m = [Text.Encoding]::ASCII.GetBytes("RAIDEN"); [Array]::Copy($m, $d, $m.Length); [IO.File]::WriteAllBytes((Join-Path $kok "build\test\disk3.img"), $d) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,readonly=on,file=build/test/disk3.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : virtio-blk, 2048 sektor (1 MiB), salt okunur, MSI-X", "disk oz sinama: salt okuma sinamasi gecti", "Cekirdek bekliyor") }
    # Kalici disk. Imaji ev sahibi bicimler ve icine dosya koyar (surucunun yazmadigi duzen);
    # calisma sonunda ev sahibi fsck yapar: FAT kopyalari, zincir/boy uyumu, sahipsiz ve cift kume.
    # fatikinci ayni imajla ikinci acilistir: yazilanlar yeniden baslatmayi atlatmali.
    @{ Ad = "fat";       Test = "";          Bellek = "512M"; Sure = 180
       Hazirla = { $i = Join-Path $kok "build\test\fat.img"; Fat32-Bicimle $i 64 1; Fat32-DosyaKoy $i "Ev Sahibi Dosyas$([char]0x131) $([char]0x11F)$([char]0xFC)$([char]0x15F).txt" ([Text.Encoding]::ASCII.GetBytes("ev sahibi yazdi: RaidenOS okudu")) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/fat.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : FAT32, /disk baglandi", "disk_sinama: izinsiz tamam", "disk_sinama: yazma tamam", "disk_sinama: kilit tutuluyor", "(disk_sinama): sonlandirildi", "disk_sinama: kilit birakilmis", "disk_sinama: paralel tamam a", "disk_sinama: paralel tamam b", "seri satiri: bitti", "NOT:disk_sinama: adim", "NOT:Sayfa hatasi")
       SeriGirdi = "calistir disk_sinama`rbekle 4000`rcalistir +yaz disk_sinama yaz`rbekle 20000`rcalistir +yaz disk_sinama tut`rbekle 2000`roldur disk_sinama`rbekle 500`rcalistir +yaz disk_sinama sonra`rbekle 3000`rcalistir +yaz disk_sinama paralel a`rcalistir +yaz disk_sinama paralel b`rbekle 25000`rbitti`r"
       BekleSonra = {
           $i = Join-Path $kok "build\test\fat.img"
           Fat32-Denetle $i
           $c = Fat32-DosyaOku $i "/rapor/T$([char]0xFC)rk$([char]0xE7)e G$([char]0xFC)nl$([char]0xFC)k Dosyas$([char]0x131).txt"
           if ($null -eq $c -or $c.Length -ne 100000) { "ev sahibi rapor dosyasini okuyamadi" }
           else { foreach ($k in @(0, 1, 511, 512, 4096, 70000, 99999)) { $b = ($k * 31 + ($k -shr 9) + 0x5A) -band 255; if ($c[$k] -ne $b) { "rapor bayti yanlis: $k" } } }
           $k = Fat32-DosyaOku $i "/kirpilan"
           if ($null -eq $k -or $k.Length -ne 4) { "kirpilan dosya yanlis" }
       } }
    @{ Ad = "fatikinci"; Test = "";          Bellek = "512M"; Sure = 90
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/fat.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : FAT32, /disk baglandi", "disk_sinama: okuma tamam", "Ev Sahibi Dosyas$([char]0x131) $([char]0x11F)$([char]0xFC)$([char]0x15F).txt", "rapor/", "seri satiri: bitti", "NOT:disk_sinama: adim", "NOT:Sayfa hatasi")
       SeriGirdi = "ls /disk`r$([char]1)calistir disk_sinama oku`rbekle 8000`rbitti`r" }
    @{ Ad = "fatro";     Test = "";          Bellek = "512M"; Sure = 90
       Hazirla = { $i = Join-Path $kok "build\test\fatro.img"; Fat32-Bicimle $i 64 1; Fat32-DosyaKoy $i "Ev Sahibi Dosyas$([char]0x131) $([char]0x11F)$([char]0xFC)$([char]0x15F).txt" ([Text.Encoding]::ASCII.GetBytes("ev sahibi yazdi: RaidenOS okudu")) ; $script:fatro_ozet = (Get-FileHash $i).Hash }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,readonly=on,file=build/test/fatro.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : FAT32, /disk baglandi (salt okunur)", "Denetim   : kalici kayit yok", "disk_sinama: salt okunur tamam", "seri satiri: bitti", "NOT:disk_sinama: adim")
       SeriGirdi = "calistir +yaz disk_sinama ro`rbekle 6000`rbitti`r"
       BekleSonra = { if ((Get-FileHash (Join-Path $kok "build\test\fatro.img")).Hash -ne $script:fatro_ozet) { "salt okunur imaj degisti" } } }
    # Dolu disk: FAT'ta birkac kume disinda hepsi kotu isaretli (33 MiB yazmadan dolar).
    @{ Ad = "fatdolu";   Test = "";          Bellek = "512M"; Sure = 120
       Hazirla = {
           $i = Join-Path $kok "build\test\fatdolu.img"; Fat32-Bicimle $i 64 1
           $d = [IO.File]::ReadAllBytes($i); $v = Fat32-Ac $i; $k = [BitConverter]::GetBytes([uint32]0x0FFFFFF7)
           for ($n = 0; $n -lt 2; $n++) { $f = $v.Fat + $n * $v.FatBoy * 512; for ($e = 60; $e -lt $v.KumeSay + 2; $e++) { [Buffer]::BlockCopy($k, 0, $d, $f + 4 * $e, 4) } }
           [IO.File]::WriteAllBytes($i, $d) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/fatdolu.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : FAT32, /disk baglandi", "disk_sinama: dolu tamam", "seri satiri: bitti", "NOT:disk_sinama: adim", "NOT:Sayfa hatasi")
       SeriGirdi = "calistir +yaz disk_sinama dolu`rbekle 8000`rbitti`r"
       BekleSonra = { Fat32-Denetle (Join-Path $kok "build\test\fatdolu.img") } }
    # Kalici denetim kaydi ve Midas: ayni imajla art arda acilislar; bozma adimlari host tarafinda.
    @{ Ad = "mid";       Test = "";          Bellek = "512M"; Sure = 240; GirisYok = $true
       Hazirla = { Fat32-Bicimle (Join-Path $kok "build\test\mid.img") 64 1 }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/mid.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 1", "midas: root ister: once root yazin", "midas: kaydi okumak icin +denetim gerekli", "disk_sinama: denetim korumasi tamam", "disk_sinama: denetim okuma tamam", "kullanim: +denetim midas <yol>", "seri satiri: bitti", "NOT:disk_sinama: adim", "NOT:Panik", "NOT:terminate:")
       SeriGirdi = (("midas /disk/hedef", "root`rkotu1", "root`rkotu2", "root`rkotu3", "root`rraiden", "midas /disk/hedef",
                     "calistir +yaz disk_sinama denetim", "bekle 1500", "calistir +yaz +denetim disk_sinama denetim_oku", "bekle 1500",
                     "yaz /disk/hedef x", "yaz /disk/hedef x", "yaz /disk/hedef x", "yaz /disk/hedef x", "yaz /disk/hedef x", "yaz /disk/a|b x", "yaz /disk/a%b x", "yaz /disk/uuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuu x", "calistir null_oku", "bekle 500", "+sina scarletquartz --sina /prog/zayif_hedef 1", "bekle 2500",
                     "+denetim midas /disk/hedef", "+denetim midas /disk/", "+denetim midas /disk/a|b", "+denetim midas /disk/bos", "+denetim midas /disk/a%b", "+denetim midas /disk/uuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuu", "+denetim midas /prog/null_oku", "+denetim midas /prog/zayif_hedef", "+denetim midas /disk/$([char]0x202E)x", "+denetim midas") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           $bolum = { param($komut)
               $i = $seri.IndexOf("raiden# $komut`n")
               if ($i -lt 0) { return $null }
               $j = $seri.IndexOf("raiden", $i + 8)
               if ($j -lt 0) { return $null }
               $seri.Substring($i, $j - $i)
           }
           $b = & $bolum "+denetim midas /disk/hedef"
           foreach ($m in "[YUKSEK] MD-S02 acilis 1", "[YUKSEK] MD-Y04 disk_sinama", "[ORTA] MD-Y02 rs x5", "kapsam: yalniz bu kayitlar") { if (-not $b -or -not $b.Contains($m)) { "hedef raporunda yok: $m" } }
           if ($b -and $b -cmatch "MD-Z0") { "saglam zincir kirik goruldu" }
           $b = & $bolum "+denetim midas /disk/"
           if (-not $b -or -not $b.Contains("MD-Y02 rs x8")) { "dizin oneki eslesmedi" }
           $b = & $bolum "+denetim midas /disk/a|b"
           if (-not $b -or -not $b.Contains("MD-Y01 rs x1") -or $b.Contains("MD-Y02 rs")) { "boru karakterli yol yanlis" }
           $b = & $bolum "+denetim midas /disk/bos"
           if (-not $b -or -not $b.Contains(" 0 eslesen;") -or $b -cmatch "MD-Y0[123]") { "ilgisiz yol eslesti" }
           $b = & $bolum "+denetim midas /disk/a%b"
           if (-not $b -or -not $b.Contains("MD-Y01 rs x1")) { "yuzdeli yol eslesmedi" }
           $b = & $bolum "+denetim midas /disk/uuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuu"
           if (-not $b -or -not $b.Contains("MD-Y01 rs x1")) { "kesik yol eslesmedi" }
           $b = & $bolum "+denetim midas /prog/null_oku"
           if (-not $b -or -not $b.Contains("[DUSUK] MD-S03 null_oku")) { "cokme izi yok" }
           $b = & $bolum "+denetim midas /prog/zayif_hedef"
           if (-not $b -or -not $b.Contains("[BILGI] MD-Y03 rs")) { "sinama izi yok" }
           if (-not $seri.Contains("Midas: /disk/.x icin")) { "yon karakteri temizlenmedi" }
           $b = & $bolum "+denetim midas /disk/hedef"
           if ($b -and $b -cnotmatch "MD-Y04 disk_sinama\n  yer: satir \d+, satir \d+, satir \d+, satir \d+, satir \d+, satir \d+\n") { "denetim kaydina girisimlerin hepsi gorunmedi" }
           Denetim-Denetle (Join-Path $kok "build\test\mid.img")
           Fat32-Denetle (Join-Path $kok "build\test\mid.img") } }
    @{ Ad = "midikinci"; Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/mid.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 2", "[ORTA] MD-Y02 rs x5", "2 acilis", "seri satiri: bitti", "NOT:MD-Z0", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/hedef") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { Denetim-Denetle (Join-Path $kok "build\test\mid.img"); Fat32-Denetle (Join-Path $kok "build\test\mid.img") } }
    @{ Ad = "midbozuk";  Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\mid.img"
           $d = Fat32-DosyaOku $i "denetim.kayit"
           $o = 0; for ($n = 0; $n -lt 2; $n++) { $o = [Array]::IndexOf($d, [byte]10, $o) + 1 }
           for ($n = 0; $n -lt 3; $n++) { $o = [Array]::IndexOf($d, [byte]124, $o) + 1 }
           $d[$o] = [byte][char]'X'
           Fat32-DosyaDegistir $i "denetim.kayit" $d }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/mid.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 3", "[YUKSEK] MD-Z01 /disk/denetim.kayit", "yer: satir 3", "seri satiri: bitti", "NOT:MD-Z02", "NOT:MD-Z04", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/hedef") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { $h = @(Denetim-Denetle (Join-Path $kok "build\test\mid.img")); if ($h.Count -ne 1 -or $h[0] -cne "satir 3: ozet") { "host denetimi uyusmadi: $h" } } }
    @{ Ad = "midsil";    Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\mid.img"
           $d = Fat32-DosyaOku $i "denetim.kayit"
           $a = [Array]::IndexOf($d, [byte]10, 0) + 1
           $b = [Array]::IndexOf($d, [byte]10, $a) + 1
           $y = New-Object byte[] $d.Length
           for ($n = 0; $n -lt $y.Length; $n++) { $y[$n] = 10 }
           [Array]::Copy($d, 0, $y, 0, $a)
           [Array]::Copy($d, $b, $y, $a, $d.Length - $b)
           Fat32-DosyaDegistir $i "denetim.kayit" $y }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/mid.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("onceki zincir kopuk", "MD-Z01 /disk/denetim.kayit", "MD-Z02 /disk/denetim.kayit", "MD-Z04 /disk/denetim.kayit", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/hedef") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { Fat32-Denetle (Join-Path $kok "build\test\mid.img") } }
    @{ Ad = "midtemiz";  Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = { Fat32-Bicimle (Join-Path $kok "build\test\midt.img") 64 1 }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/midt.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("bu kayitlarda iz yok", "1 acilis, 0 eslesen; 0 yuksek, 0 orta, 0 dusuk, 0 bilgi", "rs +denetim: bitti, cikis 0", "seri satiri: bitti", "NOT:MD-", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/x", "ps") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { Denetim-Denetle (Join-Path $kok "build\test\midt.img") } }
    @{ Ad = "midkopuk";  Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\midt.img"
           $d = Fat32-DosyaOku $i "denetim.kayit"
           $d[$d.Length - 1] = [byte][char]'x'
           Fat32-DosyaDegistir $i "denetim.kayit" $d }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/midt.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("onceki zincir kopuk", "MD-Z04 /disk/denetim.kayit", "seri satiri: bitti", "NOT:MD-Z01", "NOT:MD-Z02", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/x") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = {
           $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
           if ($seri -cnotmatch "MD-Z03 /disk/denetim.kayit\n  yer: satir 2\n") { "yarim satir yalniz kopan satir olmali" } } }
    @{ Ad = "midyer";    Test = "";          Bellek = "512M"; Sure = 180; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\midy.img"; Fat32-Bicimle $i 64 1
           Fat32-DosyaKoy $i "yer.bin" (New-Object byte[] 1024)
           Fat32-DosyaKoy $i "yer2.bin" (New-Object byte[] 32768)
           $d = [IO.File]::ReadAllBytes($i); $v = Fat32-Ac $i; $k = [BitConverter]::GetBytes([uint32]0x0FFFFFF7)
           for ($n = 0; $n -lt 2; $n++) { $f = $v.Fat + $n * $v.FatBoy * 512; for ($e = 72; $e -lt $v.KumeSay + 2; $e++) { [Buffer]::BlockCopy($k, 0, $d, $f + 4 * $e, 4) } }
           [IO.File]::WriteAllBytes($i, $d) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/midy.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 1", "disk_sinama: sel tamam", "MD-Z03 /disk/denetim.kayit", "seri satiri: bitti", "NOT:MD-Z01", "NOT:MD-Z02", "NOT:Sayfa hatasi", "NOT:Panik", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "calistir disk_sinama sel", "bekle 3000", "+yaz rm /disk/yer.bin", "bekle 2500", "+yaz rm /disk/yer2.bin", "bekle 2500", "yaz /disk/sonra x", "bekle 2500", "+denetim midas /disk/x") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = {
           $i = Join-Path $kok "build\test\midy.img"
           $h = @(Denetim-Denetle $i | Where-Object { $_ -cnotmatch ": bicim$" })
           if ($h.Count) { "dolu diskten sonra zincir bozuk: $h" }
           $m = [Text.Encoding]::UTF8.GetString((Fat32-DosyaOku $i "denetim.kayit"))
           if (-not $m.Contains("|/disk/sonra|")) { "yer acildiktan sonra kayit surmedi" }
           $kay = 0; $kac = 0; $sel = @{}
           foreach ($s in $m.Split("`n")) {
               $a = $s.Split("|")
               if ($a.Count -ne 14 -or $a[13].Length -ne 64) { continue }
               if ($a[3] -ceq "kayip") { $kay += [int]$a[9]; $kac++ }
               if ($a[12] -cmatch "^/disk/sel-\d+$") { if ($sel.ContainsKey($a[12])) { "ayni olay iki kez: $($a[12])" }; $sel[$a[12]] = 1 } }
           if ($kac -lt 1) { "kayip satiri yok" }
           if ($kay + $sel.Count -ne 400) { "kayip $kay + yazilan $($sel.Count) 400 etmiyor" }
           Fat32-Denetle $i } }
    @{ Ad = "midsentez"; Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\midz.img"; Fat32-Bicimle $i 64 1
           $u = New-Object Text.UTF8Encoding($false); $sha = [Security.Cryptography.SHA256]::Create()
           $on = "0" * 64; $n = 0; $m = New-Object Text.StringBuilder
           $ac = "|acilis|0|0|1|0|cekirdek|0|0|0|"; $yan = "|1|1|{0}|0|kabuk|0|0|0|seri"
           foreach ($g in @("1$ac", ("1|root-yanlis" + ($yan -f 2)), "2$ac", ("2|root-yanlis" + ($yan -f 2)), "2|root-giris|2|2|1|0|kabuk|0|0|0|seri",
                            "3$ac", ("3|root-yanlis" + ($yan -f 3)), "4$ac",
                            "4|dosya-reddi|1|1|3|9|p|13|0|0|/disk/hedef", "4|dosya-reddi|2|2|2|9|p|17|0|0|/disk/hedef", "4|dosya-reddi|1|1|1|9|q|13|0|0|/disk/hedefler",
                            "4|dosya-reddi|1|1|1|9|r|13|0|0|/disk/he", "4|dosya-reddi|1|1|1|9|s|13|0|0|/DISK/DENETIM.KAYIT", "4|dosya-reddi|1|1|1|9|t|13|0|0|/disk/a%7Cb%7Cc",
                            "4|uygulama|20|20|2|30|airblade|0|0|0|10.0.2.2 yanlis kod", "4|uygulama|21|21|1|30|airblade|0|0|0|10.0.2.2 yanlis kod, kod yenilendi",
                            "4|uygulama|22|22|2|30|airblade|0|0|0|10.0.2.3 yanlis kod", "4|uygulama|23|23|1|30|airblade|0|0|0|10.0.2.3 eslendi",
                            "4|uygulama|24|24|1|30|airblade|0|0|0|10.0.2.2 eslendi", "4|uygulama|25|25|2|31|airblade|0|0|0|10.0.2.2 yanlis kod",
                            "4|uygulama|26|26|1|31|airblade|0|0|0|10.0.2.2 eslendi", "4|uygulama|27|27|3|31|airblade|0|0|0|10.0.2.4 kilitliyken deneme",
                            "4|uygulama|28|28|1|32|sahte|0|0|0|10.0.2.5 kilitliyken deneme", "4|uygulama|29|29|5|31|airblade|0|0|1|10.0.2.6 yanlis kod",
                            "5$ac", "5|uygulama|1|1|1|30|airblade|0|0|0|10.0.2.2 yanlis kod", "5|uygulama|2|2|1|30|airblade|0|0|0|10.0.2.7 eslendi",
                            "5|uygulama|3|3|1|30|airblade|0|0|0|kapandi", "5|dosya-reddi|4|4|1|30|airblade|13|0|0|/disk/airblade/a kilitliyken deneme")) {
               $n++; $gv = "R1|$n|$g"
               $on = ($sha.ComputeHash($u.GetBytes("$on|$gv")) | ForEach-Object { $_.ToString("x2") }) -join ""
               [void]$m.Append("$gv|$on`n") }
           Fat32-DosyaKoy $i "denetim.kayit" $u.GetBytes($m.ToString()) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/midz.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 6", "[ORTA] MD-S01 acilis 3", "[ORTA] MD-Y02 p x5", "[YUKSEK] MD-Y04 s", "ozet: 31 satir, 6 acilis, 2 eslesen; 3 yuksek, 3 orta, 0 dusuk, 0 bilgi", "rs +denetim: bitti, cikis 1", "[DUSUK] MD-Y01 t x1", "Midas: /disk/..x icin", "scarletquartz: /disk/..y: gecersiz yol", "seri satiri: bitti",
                 "[ORTA] MD-A01 10.0.2.2 x3`n  yer: satir 15, satir 16`n", "[YUKSEK] MD-A02 10.0.2.2`n  yer: satir 19`n", "[YUKSEK] MD-A03 10.0.2.4`n  yer: satir 22`n",
                 "NOT:MD-A01 10.0.2.2 x2", "NOT:MD-A01 10.0.2.2 x4", "NOT:MD-A01 10.0.2.2 x5", "NOT:MD-A01 10.0.2.3", "NOT:MD-A02 10.0.2.3", "NOT:MD-A01 10.0.2.6", "NOT:MD-A03 10.0.2.5", "NOT:MD-A03 /disk",
                 "NOT:MD-S02", "NOT:MD-Y01 q", "NOT:MD-Y01 r", "NOT:MD-Z", "NOT:MD-S01 acilis 1", "NOT:MD-S01 acilis 2", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 1500", "+denetim midas /disk/hedef", "+denetim midas /disk/a|b|c", "+denetim midas /disk/$([char]0x202E)$([char]0x202E)x", "scarletquartz /disk/$([char]0x202E)$([char]0x202E)y", "ps") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { Denetim-Denetle (Join-Path $kok "build\test\midz.img") } }
    @{ Ad = "midsinir";  Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = {
           $i = Join-Path $kok "build\test\midl.img"; Fat32-Bicimle $i 64 1
           $son = [Text.Encoding]::ASCII.GetBytes("`nR1|5|1|acilis|0|0|1|0|cekirdek|0|0|0||" + ("a" * 64) + "`n")
           $d = New-Object byte[] (16MB)
           [Buffer]::BlockCopy($son, 0, $d, $d.Length - $son.Length, $son.Length)
           Fat32-DosyaKoy $i "denetim.kayit" $d }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/midl.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Denetim   : /disk/denetim.kayit, acilis 2", "seri satiri: bitti", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "bekle 2500", "yaz /disk/z x", "bekle 2500") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = {
           $b = Fat32-DosyaOku (Join-Path $kok "build\test\midl.img") "denetim.kayit"
           $k = [Math]::Max(0, $b.Length - 2048)
           $m = [Text.Encoding]::ASCII.GetString($b, $k, $b.Length - $k)
           if ([regex]::Matches($m, "\|sinir\|").Count -ne 1) { "sinir satiri bir kez olmali" }
           if ($m.Contains("/disk/z")) { "sinirdan sonra kayit surdu" }
           if ($b.Length -gt 16MB + 1024) { "kayit siniri asti" } } }
    @{ Ad = "midsel";    Test = "";          Bellek = "512M"; Sure = 120; GirisYok = $true
       Hazirla = { Fat32-Bicimle (Join-Path $kok "build\test\mids.img") 64 1 }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/mids.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("disk_sinama: sel tamam", "[ORTA] MD-Z05 /disk/denetim.kayit", "seri satiri: bitti", "NOT:MD-Z01", "NOT:MD-Z02", "NOT:Sayfa hatasi", "NOT:terminate:")
       SeriGirdi = (("root`rraiden", "calistir disk_sinama sel", "bekle 3000", "+denetim midas /disk/x") -join "`r$([char]1)") + "`r$([char]1)bitti`r"
       BekleSonra = { Denetim-Denetle (Join-Path $kok "build\test\mids.img") } }
    # Bozuk FAT: kok kumesi kendine donuyor, metaveride cop. Hicbir cagri takilmamali, sistem dusmemeli.
    @{ Ad = "fatbozuk";  Test = "";          Bellek = "512M"; Sure = 120
       Hazirla = {
           $i = Join-Path $kok "build\test\fatbozuk.img"; Fat32-Bicimle $i 64 1; Fat32-DosyaKoy $i "Ev Sahibi.txt" (New-Object byte[] 5000)
           # Kok saglam kalir: OVMF acilista kokte NvVars arar, kokte dongude firmware'in kendisi takilir.
           $d = [IO.File]::ReadAllBytes($i); $r = New-Object Random 11; $v = Fat32-Ac $i
           $f = $v.Fat
           [Array]::Copy([BitConverter]::GetBytes([uint32]3), 0, $d, $f + 3 * 4, 4)          # dosyanin zinciri kendine doner
           [Array]::Copy([BitConverter]::GetBytes([uint32]5), 0, $d, $f + 4 * 4, 4)          # alt dizin: 4 -> 5 -> 4
           [Array]::Copy([BitConverter]::GetBytes([uint32]4), 0, $d, $f + 5 * 4, 4)
           $o = Fat32-Lba $v 2
           while ($d[$o] -ne 0) { $o += 32 }
           $e = New-Object byte[] 32; [Array]::Copy([Text.Encoding]::ASCII.GetBytes("DONGU      "), $e, 11); $e[11] = 0x10; $e[26] = 4; [Array]::Copy($e, 0, $d, $o, 32)
           $y = New-Object byte[] 512; $r.NextBytes($y)
           [Array]::Copy($y, 0, $d, (Fat32-Lba $v 4), 512)
           for ($k = 0; $k -lt 16; $k++) { $d[(Fat32-Lba $v 5) + $k * 32] = 0x41; $d[(Fat32-Lba $v 5) + $k * 32 + 11] = 0x20 }
           [IO.File]::WriteAllBytes($i, $d) }
       QemuEk = @("-drive", "if=none,id=d0,format=raw,file=build/test/fatbozuk.img", "-device", "virtio-blk-pci,drive=d0")
       Bekle = @("Disk      : FAT32, /disk baglandi", "disk_sinama: bozuk disk dondu", "seri satiri: bitti", "NOT:disk_sinama: adim", "NOT:Sayfa hatasi", "NOT:Panik")
       SeriGirdi = "calistir +yaz disk_sinama bozuk`rbekle 20000`rbitti`r" }
    @{ Ad = "rastgeler"; Test = "";          Bellek = "512M"; QemuEk = @("-cpu", "qemu64,+rdrand")
       Bekle = @("Rastgele  : ChaCha20; kaynak RDRAND", "rastgele farkli: true", "rastgele kaynak: rdrand", "seri satiri: bitti", "NOT:kaynak zamanlama", "NOT:hata: ")
       BekleSonra = $acilislar_farkli
       SeriGirdi = ("rs rastgele.rai`r$([char]1)bitti`r") }
    @{ Ad = "rastgelez"; Test = "";          Bellek = "512M"; SahteDns = 18053; QemuEk = @("-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0")
       Bekle = @("Rastgele  : ChaCha20; kaynak zamanlama (zayif)", "rastgele farkli: true", "rastgele hatalar: true true true true true", "rastgele kaynak: zayif", "a.test 10.0.2.2 18053`ndikkat: rastgele kaynak zayif, sorgu kimligi tahmin edilebilir`na.test A 1.2.3.4", "seri satiri: bitti", "NOT:hata: ")
       BekleSonra = $acilislar_farkli
       SeriGirdi = ("rs rastgele.rai`r$([char]1)+ag dns a.test 10.0.2.2 18053`r$([char]1)bitti`r") }
    # Köprünün arkasında bir ağ kartı: tarama 0. veri yolunda kalmamalı, 64
    # bitlik BAR doğru ölçülmeli.
    @{ Ad = "pci";       Test = "";          Bellek = "512M"; Bekle = @("PCI       : 7 aygit, 2 veri yolu", "01:00.0 1AF4:1041 Ethernet", ", 64 bit", "framebuffer 00:01.0 BAR0", "10.0.2.2 ARP -> 52:55:0A:00:02:02", "Cekirdek bekliyor")
       QemuEk = @("-device", "pcie-root-port,id=rp1,chassis=1", "-netdev", "user,id=n0", "-device", "virtio-net-pci,bus=rp1,netdev=n0") }
    # SMP: tek çekirdekte trambolin kurulmaz; CEKIRDEK_AZAMI (8) üstü uyandırılmaz, yalnızca uyarılır.
    # -cpu max: AP'ler SMEP/SMAP/UMIP açık CR4'ü de kopyalamalı (öz sınama karşılaştırır).
    @{ Ad = "smp1";      Test = "";          Bellek = "512M"; Cekirdek = 1; Bekle = @("MADT: 1 cekirdek", "SMP       : tek cekirdek", "smp oz sinama: tek cekirdek, sinanacak AP yok", "Cekirdek bekliyor") }
    @{ Ad = "smpfazla";  Test = "";          Bellek = "512M"; Cekirdek = 10; QemuEk = @("-cpu", "max")
       Bekle = @("MADT: 10 cekirdek", "(UYARI: CEKIRDEK_AZAMI'dan fazlasi kaydedilmedi)", "SMP       : 10 cekirdek, BSP apic 0; 7 AP uyandi (UYARI: 2 cekirdek CEKIRDEK_AZAMI disinda, uyandirilmadi)", "smp oz sinama: 7 AP ayakta", "tlb oz sinama: AP eslemeyi onbellege aldi, BSP adresi tasidi; vurustan sonra AP yeni sayfayi gordu; kilit bekleyen AP de yanitladi", "kilit oz sinama: 8 cekirdek ayni anda: 20000 kilitli artirma, kayip yok; pmm 8 x 1000 ayir/birak, cakisma yok", "7 AP kendi tikini sayiyor", "gorev dagitimi oz sinama: 7 AP'de gorev kendi cekirdeginde calisti", "SMEP acik, SMAP acik, UMIP acik", "Cekirdek bekliyor") }
)
if ($Yalniz.Count) { $senaryolar = $senaryolar | Where-Object { $Yalniz -contains $_.Ad } }

# Tek açık port: selam yazar, gelen satırı YANKI: ile geri yollar, kapatır.
function Dinleyici-Baslat([int]$port) {
    $dinleyici = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, $port)
    $dinleyici.Start()
    $is = [PowerShell]::Create()
    [void]$is.AddScript({
        param($d)
        while ($true) {
            try { $c = $d.AcceptTcpClient() } catch { return }
            try {
                $a = $c.GetStream()
                $a.ReadTimeout = 5000
                $selam = [Text.Encoding]::ASCII.GetBytes("RAIDEN-TEST-220`r`n")
                $a.Write($selam, 0, $selam.Length)
                $b = New-Object byte[] 256
                $n = $a.Read($b, 0, 256)
                if ($n -gt 0) {
                    $cevap = [Text.Encoding]::ASCII.GetBytes("YANKI:" + [Text.Encoding]::ASCII.GetString($b, 0, $n))
                    $a.Write($cevap, 0, $cevap.Length)
                }
            } catch { } finally { $c.Close() }
        }
    }).AddArgument($dinleyici)
    [void]$is.BeginInvoke()
    $dinleyici
}

# Konuga disaridan baglanan istemci: QEMU hostfwd ile konuktaki dinleyiciye ulasir, iki kez
# MERHABA-n yollar, RAIDEN-SUNUCU cevabini DOGRU: ile geri yollar. Konuk dinlemiyorsa yeniden dener.
function Istemci-Baslat([int]$port) {
    $is = [PowerShell]::Create()
    $seri = Join-Path $kok "build\test\seri.log"
    [void]$is.AddScript({
        param($port, $seri)
        # Konuk dinlemeden baglanilirsa slirp eski denemeyi birikimde tutup ikinci baglantinin yerine verebilir.
        $son = [DateTime]::Now.AddSeconds(90)
        while ([DateTime]::Now -lt $son) {
            try {
                $f = [IO.File]::Open($seri, 'Open', 'Read', 'ReadWrite')
                try { $t = (New-Object IO.StreamReader($f)).ReadToEnd() } finally { $f.Close() }
                if ($t.Contains("dinle_sinama: 8080 dinleniyor")) { break }
            } catch { }
            Start-Sleep -Milliseconds 200
        }
        $tamam = 0
        while ($tamam -lt 2) {
            $c = $null
            try {
                $c = [Net.Sockets.TcpClient]::new()
                $c.Connect("127.0.0.1", $port)
                $a = $c.GetStream()
                $a.ReadTimeout = 3000
                $m = [Text.Encoding]::ASCII.GetBytes("MERHABA-$($tamam + 1)`n")
                $a.Write($m, 0, $m.Length)
                $b = New-Object byte[] 256
                $n = 0
                while ($n -lt 256) {
                    $k = $a.Read($b, $n, 256 - $n)
                    if ($k -le 0) { break }
                    $n += $k
                    if ($b[$n - 1] -eq 10) { break }
                }
                $cevap = [Text.Encoding]::ASCII.GetString($b, 0, $n).Trim()
                if ($cevap.StartsWith("RAIDEN-SUNUCU:")) {
                    $d = [Text.Encoding]::ASCII.GetBytes("DOGRU:$cevap`n")
                    $a.Write($d, 0, $d.Length)
                    $tamam++
                    Start-Sleep -Milliseconds 300
                }
            } catch { } finally { if ($c) { $c.Close() } }
            Start-Sleep -Milliseconds 500
        }
    }).AddArgument($port).AddArgument($seri)
    [void]$is.BeginInvoke()
    $nesne = [PSCustomObject]@{ Is = $is }
    $nesne | Add-Member -MemberType ScriptMethod -Name Stop -Value { $this.Is.Stop(); $this.Is.Dispose() }
    $nesne
}

# Seri gunlukteki son "denetim" listesinden verilen surecin uygulama satirlari; kimlik ve zaman sabitlenir.
function Denetim-Uygulama([string]$ad) {
    $seri = [IO.File]::ReadAllText((Join-Path $kok "build\test\seri.log")) -replace "`r", ""
    $i = $seri.LastIndexOf("raiden# denetim`n")
    if ($i -lt 0) { return @() }
    @(foreach ($m in [regex]::Matches($seri.Substring($i), '(?m)^#\d+ \d+\.\d{3} s (uygulama\S* surec \d+ \(' + $ad + '\) .+)$')) {
        $m.Groups[1].Value -replace 'surec [1-9]\d*', 'surec N' -replace 'son \d+\.\d{3} s', 'son T' })
}

# Beklenen uygulama satirlari ile gelenler ayni degilse ilk farki dondurur.
# Diske yazilmis kayit birlestirilmez; disk yazicisi ayni olaylarin arasina denk gelirse satir ikiye bolunur.
# Bu zamanlamaya bagli oldugundan art arda ayni satirlar burada tek satira toplanir.
function Denetim-Karsilastir([string]$ad, [string[]]$beklenen) {
    $gelen = [Collections.Generic.List[string]]::new()
    $oz = ""; $say = 0
    foreach ($s in @(Denetim-Uygulama $ad)) {
        $m = [regex]::Match($s, '^(.*?)(?: x(\d+), son T)?$')
        $b = $m.Groups[1].Value; $c = if ($m.Groups[2].Success) { [int]$m.Groups[2].Value } else { 1 }
        if ($say -gt 0 -and $b -ceq $oz) { $say += $c; $gelen[$gelen.Count - 1] = "$oz x$say, son T"; continue }
        $oz = $b; $say = $c; $gelen.Add($s)
    }
    $n = [Math]::Max($beklenen.Count, $gelen.Count)
    for ($k = 0; $k -lt $n; $k++) { if ($beklenen[$k] -cne $gelen[$k]) { return "denetim satir $($k + 1): beklenen [$($beklenen[$k])] gelen [$($gelen[$k])]" } }
}

# tools/tls-istemci.py: konuktaki tls_sinama'ya baglanir, sonucunu build\test\tls-istemci.log'a yazar.
function AirbladeIstemci-Baslat([int]$port, [string]$kip = "pano") {
    $g = Join-Path $kok "build\test\airblade-istemci.log"
    Remove-Item $g -ErrorAction SilentlyContinue
    $seri = Join-Path $kok "build\test\seri.log"
    if ($kip -eq "java") {
        $s = Join-Path $kok "build\test\java"
        $a = Join-Path $kok "android\airblade-yardimci"
        Remove-Item $s -Recurse -Force -ErrorAction SilentlyContinue
        & javac -encoding UTF-8 -d $s (Join-Path $a "src\os\raiden\airblade\Protokol.java") (Join-Path $a "src\os\raiden\airblade\Baglanti.java") (Join-Path $a "src\os\raiden\airblade\Yoklayici.java") (Join-Path $a "sinama\os\raiden\airblade\Sinama.java") 2>&1 | Out-Null
        $p = Start-Process -FilePath java -ArgumentList "-cp `"$s`" os.raiden.airblade.Sinama $port `"$seri`" `"$g`"" -WindowStyle Hidden -PassThru
    } else {
        $p = Start-Process -FilePath python -ArgumentList "`"$(Join-Path $PSScriptRoot 'airblade-istemci.py')`" $port `"$seri`" `"$g`" $kip" -WindowStyle Hidden -PassThru
    }
    $p | Add-Member -MemberType ScriptMethod -Name Stop -Value { if (-not $this.HasExited) { $this.Kill() } }
    $p
}

function TlsIstemci-Baslat([int]$port) {
    $g = Join-Path $kok "build\test\tls-istemci.log"
    Remove-Item $g -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath python -ArgumentList "`"$(Join-Path $PSScriptRoot 'tls-istemci.py')`" $port `"$g`"" -WindowStyle Hidden -PassThru
    $p | Add-Member -MemberType ScriptMethod -Name Stop -Value { if (-not $this.HasExited) { $this.Kill() } }
    $p
}

# tools/tls-sunucu.py: konuktaki https istemcisini karsilar, sonucunu build\test\tls-sunucu.log'a yazar.
function TlsSunucu-Baslat([int]$port) {
    $g = Join-Path $kok "build\test\tls-sunucu.log"
    Remove-Item $g -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath python -ArgumentList "`"$(Join-Path $PSScriptRoot 'tls-sunucu.py')`" $port `"$g`"" -WindowStyle Hidden -PassThru
    $p | Add-Member -MemberType ScriptMethod -Name Stop -Value { if (-not $this.HasExited) { $this.Kill() } }
    $p
}

# tools/sahte-kart.py: COM2'ye baglanan sahte ESP32; gunlugu build\test\sahte-kart.log.
function SahteKart-Baslat([string]$sira) {
    $g = Join-Path $kok "build\test\sahte-kart.log"
    Remove-Item $g -ErrorAction SilentlyContinue
    $p = Start-Process -FilePath python -ArgumentList "`"$(Join-Path $PSScriptRoot 'sahte-kart.py')`" $kart_port `"$g`" $sira" -WindowStyle Hidden -PassThru
    $p | Add-Member -MemberType ScriptMethod -Name Stop -Value { if (-not $this.HasExited) { $this.Kill() } }
    $p
}

# Sinama icin sahte DNS: 10.0.2.2 uzerinden konuk buna ulasir. Soruya gore hazir (cogu
# bozuk ya da sahte) cevap yollar; gercek cozucu ve internet devrede degil.
function Dns-Baslat([int]$port) {
    $u = [Net.Sockets.UdpClient]::new([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, $port))
    $is = [PowerShell]::Create()
    [void]$is.AddScript({
        param($u)
        function A([byte[]]$ip) { [byte[]](0xC0, 12, 0, 1, 0, 1, 0, 0, 1, 44, 0, 4) + $ip }
        function Paket([byte[]]$kimlik, [int]$ust, [int]$alt, [int]$adet, [byte[]]$soru, [byte[]]$kayit) {
            [byte[]]($kimlik + [byte[]]($ust, $alt, 0, 1, 0, $adet, 0, 0, 0, 0) + $soru + $kayit)
        }
        $uc = [Net.IPEndPoint]::new([Net.IPAddress]::Any, 0)
        while ($true) {
            try { $b = $u.Receive([ref]$uc) } catch { if (-not $u.Client) { return }; continue }
            try {
                [byte[]]$kimlik = $b[0..1]
                [byte[]]$soru = $b[12..($b.Length - 1)]
                $ad = ""; $k = 0
                while ($soru[$k]) { $ad += [Text.Encoding]::ASCII.GetString($soru, $k + 1, $soru[$k]) + "."; $k += $soru[$k] + 1 }
                $kapanis = 12 + $soru.Length
                $tamam = 0x81, 0x80
                $yanit = @()
                switch ($ad) {
                    "a.test." { $yanit = , (Paket $kimlik 0x81 0x80 2 $soru ((A (1, 2, 3, 4)) + (A (5, 6, 7, 8)))) }
                    "cname.test." {
                        [byte[]]$c = [byte[]](0xC0, 12, 0, 5, 0, 1, 0, 0, 0, 60, 0, 8, 5) + [Text.Encoding]::ASCII.GetBytes("hedef") + [byte[]](0xC0, 18)
                        $yanit = , (Paket $kimlik 0x81 0x80 2 $soru ($c + (A (9, 9, 9, 9))))
                    }
                    "yok.test." { $yanit = , (Paket $kimlik 0x81 0x83 0 $soru @()) }
                    "hata.test." { $yanit = , (Paket $kimlik 0x81 0x82 0 $soru @()) }
                    "bos.test." { $yanit = , (Paket $kimlik 0x81 0x80 0 $soru @()) }
                    "kesik.test." { $yanit = , (Paket $kimlik 0x83 0x80 1 $soru (A (1, 1, 1, 1))) }
                    "dongu.test." {
                        $kapanis2 = $kapanis
                        $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](1, 0x78, 0xC0, $kapanis2, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1)))
                    }
                    "ileri.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xFF, 0xFF, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1))) }
                    "kisa.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 1, 0, 200, 1, 1, 1, 1))) }
                    "a3.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 1, 0, 3, 1, 1, 1))) }
                    "ust.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0x46, 0x78, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1))) }
                    "kimlik.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru (A (1, 1, $kimlik[0], $kimlik[1]))) }
                    "dongu0.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, $kapanis, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1))) }
                    "ust2.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0x40) + [byte[]](,0x78 * 64) + [byte[]](0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1))) }
                    "boy.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 28, 0, 1, 0, 0, 0, 1, 0, 200))) }
                    "a5.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 1, 0, 5, 1, 1, 1, 1, 1))) }
                    "uzun.test." {
                        [byte[]]$e = [byte[]](0x3F) + [byte[]](,0x78 * 63)
                        $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ($e + $e + $e + $e + $e + [byte[]](0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 4, 1, 1, 1, 1)))
                    }
                    "qd.test." {
                        [byte[]]$iki = $kimlik + [byte[]](0x81, 0x80, 0, 2, 0, 1, 0, 0, 0, 0) + $soru + (A (6, 6, 6, 9))
                        $yanit = $iki, (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 5)))
                    }
                    "az.test." { $yanit = $kimlik, (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 4))) }
                    "esc.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 5, 0, 1, 0, 0, 0, 1, 0, 5, 3, 0x61, 27, 0x62, 0))) }
                    "tur.test." { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru ([byte[]](0xC0, 12, 0, 28, 0, 1, 0, 0, 0, 1, 0, 2, 1, 1))) }
                    "sahte.test." {
                        [byte[]]$yanlis = [byte]($kimlik[0] -bxor 1), $kimlik[1]
                        $yanit = (Paket $yanlis 0x81 0x80 1 $soru (A (6, 6, 6, 6))), (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 7)))
                    }
                    "soru.test." {
                        [byte[]]$oteki = $soru.Clone(); $oteki[1] = 0x78
                        $yanit = (Paket $kimlik 0x81 0x80 1 $oteki (A (6, 6, 6, 7))), (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 8)))
                    }
                    "kayip.test." {
                        # Ilk soru kaybolmus gibi: yalnizca yenilemeye cevap ver.
                        if ($kayip_goruldu) { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 6))) }
                        $kayip_goruldu = $true
                    }
                    "qr.test." { $yanit = (Paket $kimlik 0x01 0x80 1 $soru (A (6, 6, 6, 8))), (Paket $kimlik 0x81 0x80 1 $soru (A (7, 7, 7, 9))) }
                    default { if ($ad.Length -gt 200) { $yanit = , (Paket $kimlik 0x81 0x80 1 $soru (A (2, 5, 3, 0))) } }
                }
                foreach ($p in $yanit) { [void]$u.Send([byte[]]$p, $p.Length, $uc) }
            } catch { }
        }
    }).AddArgument($u)
    [void]$is.BeginInvoke()
    $u | Add-Member -MemberType ScriptMethod -Name Stop -Value { $this.Close() }
    $u
}

# Sahte ag ayri bir aractir: tools/sahte-lan.py. Yalnizca geri donus adresinde QEMU ile konusur.
function Lan-Baslat {
    $p = Start-Process -FilePath python -ArgumentList "`"$(Join-Path $PSScriptRoot 'sahte-lan.py')`"" -WindowStyle Hidden -PassThru
    $p | Add-Member -MemberType ScriptMethod -Name Stop -Value { if (-not $this.HasExited) { $this.Kill() } }
    $p
}

# Izin veren senaryo once root olur; izin vermeyen sifirsiz kalir, kisitli kabuk da sinansin.
function Root-Girisli($s) {
    if ($s.GirisYok -or $s.SeriGirdi -cnotmatch '\+(ag|tara|yaz|yakala|sina|ekran|dinle)\b') { return $s.SeriGirdi }
    $parola = if ($env:RAIDEN_ROOT_PAROLA) { $env:RAIDEN_ROOT_PAROLA } else { "raiden" }
    "root`r$parola`r$([char]1)" + $s.SeriGirdi
}

function Sayi([string]$metin, [string]$desen) {
    $m = [regex]::Match($metin, $desen)
    if ($m.Success) { [int]$m.Groups[1].Value } else { $null }
}

function Terminal-Yazisi-Var([string]$png) {
    if (-not (Test-Path $png)) { return $false }
    Add-Type -AssemblyName System.Drawing
    $resim = New-Object System.Drawing.Bitmap $png
    try {
        $adet = 0
        for ($y = 0; $y -lt $resim.Height; $y += 2) {
            for ($x = 0; $x -lt $resim.Width; $x += 2) {
                $p = $resim.GetPixel($x, $y)
                if ($p.R -eq 196 -and $p.G -eq 196 -and $p.B -eq 206) { $adet++ }
            }
        }
        if ($adet -lt 200) { return $false }
        for ($y = 0; $y -lt [int]($resim.Height / 6); $y++) {
            for ($x = 0; $x -lt $resim.Width; $x++) {
                $p = $resim.GetPixel($x, $y)
                if ($p.R -eq 255 -and $p.G -eq 190 -and $p.B -eq 160) { return $true }
            }
        }
        return $false
    } finally { $resim.Dispose() }
}

$turlar = foreach ($s in $senaryolar) {
    $derlendi = $false
    for ($tur = 1; $tur -le $Tekrar; $tur++) {
        $gunluk = Join-Path $kok "build\test-$($s.Ad).log"
        Remove-Item (Join-Path $kok "build\test\seri.log") -ErrorAction SilentlyContinue
        $saat = [Diagnostics.Stopwatch]::StartNew()
        try {
            if ($tur -gt 1 -and -not $derlendi) { throw "ilk turda derlenemedi" }
            $ek = if ($s.Tuslar -and $s.SeriGirdi) { @{ Tuslar = $s.Tuslar; SeriGirdi = (Root-Girisli $s); Bekle = "seri satiri:" } }
                  elseif ($s.Tuslar) { @{ Tuslar = $s.Tuslar; Bekle = "klavye satiri:" } }
                  elseif ($s.SeriGirdi) { @{ SeriGirdi = (Root-Girisli $s); Bekle = "seri satiri:" } }
                  else { @{} }
            if ($s.QemuEk) { $ek.QemuEk = $s.QemuEk }
            if ($s.Cozunurluk) { $ek.Cozunurluk = $s.Cozunurluk }
            if ($s.Hazirla) { & $s.Hazirla }
            if ($s.Sure) { $ek.Sure = $s.Sure }
            if ($s.Cekirdek) { $ek.Cekirdek = $s.Cekirdek }
            $dinleyiciler = @(foreach ($port in @($s.Dinleyici)) { if ($port) { Dinleyici-Baslat $port } })
            if ($s.SahteDns) { $dinleyiciler += Dns-Baslat $s.SahteDns }
            if ($s.SahteLan) { $dinleyiciler += Lan-Baslat }
            if ($s.Istemci) { $dinleyiciler += Istemci-Baslat $s.Istemci }
            if ($s.TlsIstemci) { $dinleyiciler += TlsIstemci-Baslat $s.TlsIstemci }
            if ($s.TlsSunucu) { $dinleyiciler += TlsSunucu-Baslat $s.TlsSunucu }
            if ($s.SahteKart) { $dinleyiciler += SahteKart-Baslat $(if ($s.SahteKart -is [string]) { $s.SahteKart } else { "kart" }) }
            if ($s.AirbladeIstemci) { $dinleyiciler += AirbladeIstemci-Baslat $s.AirbladeIstemci $(if ($s.AirbladeKip) { $s.AirbladeKip } else { "pano" }) }
            try {
                $parola_eski = $env:RAIDEN_ROOT_PAROLA
                if ($s.RootParola) { $env:RAIDEN_ROOT_PAROLA = $s.RootParola }
                try { & "$kok\tools\boot-testi.ps1" -Test $s.Test -Bellek $s.Bellek -Derlemeden:($tur -gt 1) @ek *> $gunluk }
                finally { $env:RAIDEN_ROOT_PAROLA = $parola_eski }
            } finally {
                foreach ($d in $dinleyiciler) { $d.Stop() }
            }
            $acilis = $LASTEXITCODE -eq 0
            $derlendi = $true
        } catch {
            # Derleme hatası boot-testi'ni istisnayla keser; diğer senaryolar sürsün.
            "$_" | Add-Content $gunluk
            $acilis = $false
        }
        $saat.Stop()
        # Seri çıktı + günlük: günlükte sembolleştirilmiş yığın izi (işlev adları) da var.
        $metin = "$(Get-Content (Join-Path $kok "build\test\seri.log") -Raw -Encoding UTF8 -ErrorAction SilentlyContinue)`n$(Get-Content $gunluk -Raw -ErrorAction SilentlyContinue)".Replace("`r", "")
        # Derleme çıktısından hesaplanan beklentiler: host araçları bağımsız tanık olur.
        $bekle = @($s.Bekle) + @(if ($s.BekleSonra -and $derlendi) { & $s.BekleSonra })
        # "NOT:" ile başlayan beklenti çıktıda bulunmamalı.
        $eksik = @($bekle | Where-Object {
            if ($_.StartsWith("NOT:")) { $metin -and $metin.Contains($_.Substring(4)) }
            else { -not $metin -or -not $metin.Contains($_) }
        })
        if ($s.EkranYazi -and $acilis -and -not (Terminal-Yazisi-Var (Join-Path $kok "build\test\ekran.png"))) { $eksik += "ekranda terminal yazisi ya da cubuk imi yok" }
        if ($s.EkranPiksel -and $acilis) {
            Add-Type -AssemblyName System.Drawing
            # Altinci oge varsa piksel, senaryonun ortasinda alinan build\test\ekran-<oge>.png'den okunur.
            $resimler = @{}
            try {
                foreach ($b in $s.EkranPiksel) {
                    $dosya = if ($b.Count -gt 5) { "ekran-$($b[5]).png" } else { "ekran.png" }
                    if (-not $resimler.ContainsKey($dosya)) {
                        $yol = Join-Path $kok "build\test\$dosya"
                        $resimler[$dosya] = if (Test-Path $yol) { New-Object System.Drawing.Bitmap $yol } else { $null }
                    }
                    $resim = $resimler[$dosya]
                    if ($null -eq $resim) { $eksik += "$dosya yok"; continue }
                    $p = $resim.GetPixel($b[0], $b[1])
                    $ek = if ($b.Count -gt 5) { " $($b[5])" } else { "" }
                    if ($p.R -ne $b[2] -or $p.G -ne $b[3] -or $p.B -ne $b[4]) { $eksik += "piksel$ek ($($b[0]),$($b[1])) $($p.R),$($p.G),$($p.B) oldu" }
                }
            } finally { foreach ($r in $resimler.Values) { if ($r) { $r.Dispose() } } }
        }
        $gecti = $acilis -and $eksik.Count -eq 0
        $kisa = $eksik | ForEach-Object { if ($_.Length -gt 70) { $_.Substring(0, 70) + "..." } else { $_ } }
        $not = if ($gecti) { "" } elseif (-not $acilis) { "bitis metni gelmedi" } else { "eksik: $($kisa -join ' | ')" }
        # Kalıcı kanıt: başarısız turun günlüğü bir sonraki turda ezilmesin.
        if (-not $gecti -and $Tekrar -gt 1) { Copy-Item $gunluk (Join-Path $kok "build\test-$($s.Ad)-hata$tur.log") }

        [pscustomobject]@{
            Ad     = $s.Ad
            Tur    = $tur
            Gecti  = $gecti
            Sure   = [int]$saat.Elapsed.TotalMilliseconds
            Tik    = Sayi $metin "PIT'in 50 ms'sinde (\d+) tik"
            Acilis = Sayi $metin "acilistan beri (\d+) ms"
            Uyari  = $metin.Contains("UYARI:")
            Not    = $not
        }
    }
}

# Son derleme bir test derlemesi olabilir; çalışma alanını normal imajla bırak.
& "$kok\build.ps1" *> $null
$turlar | Export-Csv (Join-Path $kok "build\kararlilik.csv") -NoTypeInformation -Encoding UTF8

foreach ($grup in $turlar | Group-Object Ad) {
    $t = @($grup.Group)
    $gecen = @($t | Where-Object Gecti).Count
    $renk = if ($gecen -eq $t.Count) { "Green" } else { "Red" }
    $durum = if ($Tekrar -eq 1) { if ($gecen) { "GECTI" } else { "KALDI" } } else { "{0,3}/{1}" -f $gecen, $t.Count }
    $tikler = @($t | Where-Object { $null -ne $_.Tik } | ForEach-Object Tik)
    $ek = if ($tikler.Count) { "  tik {0}-{1}" -f ($tikler | Measure-Object -Minimum).Minimum, ($tikler | Measure-Object -Maximum).Maximum } else { "" }
    $uyari = @($t | Where-Object Uyari).Count
    if ($uyari) { $ek += "  UYARI x$uyari" }
    $hatalar = @($t | Where-Object { -not $_.Gecti } | ForEach-Object { "#$($_.Tur) $($_.Not)" })
    if ($hatalar.Count) { $ek += "  ($($hatalar -join '; '))" }
    Write-Host ("{0,-10} {1}{2}" -f $grup.Name, $durum, $ek) -ForegroundColor $renk
}

$gecen = @($turlar | Where-Object Gecti).Count
$toplam = @($turlar).Count
$oran = if ($toplam) { 100.0 * ($toplam - $gecen) / $toplam } else { 0 }
Write-Host ("{0}/{1} tur gecti; hata orani %{2:N1}. Ayrintilar: build\test-<ad>.log, build\kararlilik.csv" -f $gecen, $toplam, $oran)
if ($gecen -ne $toplam) { exit 1 }
