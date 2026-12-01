# Pencere açmadan RaidenOS'u başlatır, seri çıktıda beklenen metni arar ve
# ekran görüntüsü alır. Her fazın kilometre taşı buradan doğrulanacak.
#
#   ./tools/boot-testi.ps1                      # çekirdek sonuna kadar açılmalı
#   ./tools/boot-testi.ps1 -Test sayfa          # kasıtlı çökme; döküm beklenir
#   ./tools/boot-testi.ps1 -Bekle "ayakta" -Sure 20
#   ./tools/boot-testi.ps1 -Bellek 6G           # 4 GiB üstü RAM yolu
#   ./tools/tum-testler.ps1                     # bütün senaryolar, tek özet

param(
    [string]$Bekle = "",
    [ValidateSet("", "sayfa", "ud", "bolme", "cift", "panik", "derin", "tamponsuz", "ciftbirak", "ramdisi", "null", "yazkod", "nx", "yigin", "obekcift", "obekuaf", "obektasma", "kesmepanik", "kesmeyok", "isyigini", "gorevpanik", "yazimpanik", "gsbozuk", "kilitiki")]
    [string]$Test = "",
    [int]$Sure = 30,
    [string]$Bellek = "512M",
    # QEMU -smp: AP uyandırma her açılışta sınansın diye varsayılan 4.
    [int]$Cekirdek = 4,
    # "Cekirdek bekliyor" görülünce QEMU monitöründen sırayla basılacak
    # tuşlar (sendkey adları: "shift-a", "alt_r-q", "apostrophe", "ret"…).
    # Ardından $Bekle aranır.
    [string[]]$Tuslar = @(),
    # Aynı anda seri porta (RaidenTerminal'e yazılmış gibi) UTF-8 olarak
    # gönderilecek metin. Verilirse seri port bir TCP soketine bağlanır;
    # çekirdeğin çıktısı soketin logfile'ından yine seri.log'a düşer.
    [string]$SeriGirdi = "",
    # Yükleyiciden istenecek çözünürlük kutusu ("1280x720"); run.ps1'in
    # yaptığı gibi build/esp/raiden/ekran.txt'ye yazılır.
    [string]$Cozunurluk = "",
    # Beklenen metin görüldükten sonra ekran görüntüsünden önce kaç saniye
    # beklensin (gösterinin ilerideki bir anını yakalamak için).
    [int]$EkranBekle = 0,
    # 1'den büyükse 150 ms arayla bu kadar görüntü (ekran-1.png…): animasyon için.
    [int]$EkranAdet = 1,
    # QEMU'ya eklenecek bağımsız değişkenler (ör. köprü arkasında ağ kartı).
    [string[]]$QemuEk = @(),
    [switch]$Derlemeden     # build/esp'deki imajı olduğu gibi aç (tekrarlı ölçüm)
)

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot
Set-Location $kok

if (-not $Bekle) { $Bekle = if ($Test) { "Sistem durduruldu" } else { "Cekirdek bekliyor" } }

if (-not $Derlemeden) { & "$kok\build.ps1" -Test $Test }
$ekran_dosyasi = Join-Path $kok "build\esp\raiden\ekran.txt"
if ($Cozunurluk) { [IO.File]::WriteAllText($ekran_dosyasi, $Cozunurluk) }
else { Remove-Item $ekran_dosyasi -ErrorAction SilentlyContinue }

$qemu = "C:\Program Files\qemu\qemu-system-x86_64.exe"
$ovmf = "C:\Program Files\qemu\share\edk2-x86_64-code.fd"
$test_klasoru = Join-Path $kok "build\test"     # dikkat: PowerShell'de $test == $Test
New-Item -ItemType Directory -Force $test_klasoru | Out-Null
$seri = Join-Path $test_klasoru "seri.log"
$ekran = Join-Path $test_klasoru "ekran.png"
Remove-Item $seri, $ekran, (Join-Path $test_klasoru "ekran-ara*.png") -ErrorAction SilentlyContinue

# RAIDEN_PORT_TABANI: ikinci bir calisma agacindaki takimla ayni anda kosmak icin.
$port = if ($env:RAIDEN_PORT_TABANI) { [int]$env:RAIDEN_PORT_TABANI } else { 4455 }
$seri_port = $port + 1
$seri_arg = if ($SeriGirdi) {
    "-chardev", "socket,id=seri0,host=127.0.0.1,port=$seri_port,server=on,wait=off,logfile=build/test/seri.log",
    "-serial", "chardev:seri0"
} else {
    "-serial", "file:build/test/seri.log"
}
# RAIDEN_HIZLANDIRICI=whpx: takim Windows donanim sanallastirmasiyla (WHPX) kosar.
$hiz_arg = if ($env:RAIDEN_HIZLANDIRICI) { @("-accel", $env:RAIDEN_HIZLANDIRICI) } else { @() }
# WHPX'te -cpu max OVMF'yi dusurur (MSR 0x3A); ayni korumalar run.ps1'deki gibi qemu64'e eklenir.
if ($env:RAIDEN_HIZLANDIRICI -eq "whpx") {
    for ($i = 0; $i -lt $QemuEk.Count - 1; $i++) {
        if ($QemuEk[$i] -eq "-cpu" -and $QemuEk[$i + 1] -eq "max") { $QemuEk[$i + 1] = "qemu64,-svm,+smep,+smap,+umip,+rdrand,+rdseed" }
    }
}
$surec = Start-Process $qemu -PassThru -WindowStyle Hidden -ArgumentList (@(
    "-machine", "q35", "-m", $Bellek, "-smp", $Cekirdek,
    "-drive", "if=pflash,format=raw,readonly=on,file=`"$ovmf`"",
    "-drive", "format=raw,file=fat:rw:build/esp",
    "-display", "none") + $hiz_arg + $seri_arg + @(
    "-monitor", "tcp:127.0.0.1:${port},server,nowait",
    "-net", "none", "-no-reboot"
) + $QemuEk)
. "$kok\tools\zamanlayici-cozunurlugu.ps1"
Zamanlayiciyi-Kisma $surec

function Monitor([string]$komut) {
    $istemci = New-Object System.Net.Sockets.TcpClient("127.0.0.1", $port)
    $akis = $istemci.GetStream()
    $yazici = New-Object System.IO.StreamWriter($akis)
    $yazici.Write("$komut`n"); $yazici.Flush()
    Start-Sleep -Milliseconds 500
    $istemci.Close()
}

# Bütün tuşlar tek bağlantıdan: Monitor()'ün komut başına 500 ms'si uzun
# bir dizide saniyeleri bulur. sendkey tuşu 100 ms basılı tutar; araya pay.
function Tuslari-Gonder([string[]]$tuslar) {
    $istemci = New-Object System.Net.Sockets.TcpClient("127.0.0.1", $port)
    $yazici = New-Object System.IO.StreamWriter($istemci.GetStream())
    foreach ($tus in $tuslar) {
        if ($tus -eq "bekle") { Start-Sleep -Seconds 2; continue }
        if ($tus.StartsWith("dur:")) { Start-Sleep -Milliseconds ([int]$tus.Substring(4)); continue }
        if ($tus.StartsWith("mon:")) { $yazici.Write($tus.Substring(4) + "`n"); $yazici.Flush(); Start-Sleep -Milliseconds 150; continue }
        $yazici.Write("sendkey $tus`n"); $yazici.Flush()
        Start-Sleep -Milliseconds 150
    }
    Start-Sleep -Milliseconds 300
    $istemci.Close()
}

# Terminal gibi: bayt bayt, aralarda kısa bekleme (FIFO zaman aşımı
# kesmesi de sınansın; tek parça gönderim yalnızca eşik kesmesini dener).
function Seriye-Gonder([string]$metin) {
    $istemci = New-Object System.Net.Sockets.TcpClient("127.0.0.1", $seri_port)
    $akis = $istemci.GetStream()
    $istem = { ([regex]::Matches("$(Get-Content $seri -Raw -ErrorAction SilentlyContinue)", "raiden[>#] ")).Count }
    # Çıktı logfile'dan okunur ama soketten de boşaltılmalı: tampon dolunca QEMU neredeyse durur.
    $cop = New-Object byte[] 65536
    $bosalt = { while ($akis.DataAvailable) { [void]$akis.Read($cop, 0, $cop.Length) } }
    # Açılıştaki ilk istem de "yeni" sayılmasın: görülene dahil olana dek bekle.
    if ($metin.Contains([string][char]1)) {
        $son = (Get-Date).AddSeconds(30)
        while ((& $istem) -lt 1 -and (Get-Date) -lt $son) { & $bosalt; Start-Sleep -Milliseconds 50 }
    }
    $gorulen = & $istem
    $hizli = $false
    $mon = $null
    $metin_bekle = $null
    $isaret = 0
    $boy = { $f = Get-Item $seri -ErrorAction SilentlyContinue; if ($f) { $f.Length } else { 0 } }
    foreach ($b in [Text.Encoding]::UTF8.GetBytes($metin)) {
        if ($b -eq 6) {    # iki [char]6 arası QEMU monitör komutudur: seri satırların arasına fare olayı girer
            if ($null -eq $mon) { $mon = New-Object System.Collections.Generic.List[byte] }
            else { $isaret = & $boy; Monitor ([Text.Encoding]::UTF8.GetString($mon.ToArray())); $mon = $null }
            continue
        }
        if ($null -ne $mon) { $mon.Add($b); continue }
        if ($b -eq 7) {    # iki [char]7 arasi metin: son gonderimden sonra seride gorunene dek bekle (en cok 60 s)
            if ($null -eq $metin_bekle) { $metin_bekle = New-Object System.Collections.Generic.List[byte]; continue }
            $aranan = [Text.Encoding]::UTF8.GetString($metin_bekle.ToArray()); $metin_bekle = $null
            $son = (Get-Date).AddSeconds(60)
            while ((Get-Date) -lt $son) {
                $okunan = ""
                try {
                    $fs = [IO.File]::Open($seri, "Open", "Read", "ReadWrite")
                    try { if ($fs.Length -gt $isaret) { $parca = New-Object byte[] ($fs.Length - $isaret); [void]$fs.Seek($isaret, "Begin"); $n = $fs.Read($parca, 0, $parca.Length); $okunan = [Text.Encoding]::UTF8.GetString($parca, 0, $n) } } finally { $fs.Close() }
                } catch {}
                if ($okunan.Contains($aranan)) { break }
                & $bosalt; Start-Sleep -Milliseconds 50
            }
            continue
        }
        if ($null -ne $metin_bekle) { $metin_bekle.Add($b); continue }
        if ($b -eq 5) {    # yapıştırma: aradaki baytlar beklemesiz gider
            $hizli = -not $hizli
            continue
        }
        if ($b -eq 1) {
            # Yeni istem gelmeden bir sonraki satırı yazma: yankı sürecin çıktısına karışır.
            # 60 s: derin.rai'nin 200 x 500 karelik istisna döngüsü QEMU'da ~30 s sürer.
            $son = (Get-Date).AddSeconds(60)
            while ((& $istem) -le $gorulen -and (Get-Date) -lt $son) { & $bosalt; Start-Sleep -Milliseconds 50 }
            $gorulen = & $istem
            continue
        }
        if ($b -eq 2) {    # süreç işe koyulsun
            $saat = [Diagnostics.Stopwatch]::StartNew()
            while ($saat.ElapsedMilliseconds -lt 2000) { & $bosalt; Start-Sleep -Milliseconds 20 }
            continue
        }
        $isaret = & $boy
        $akis.WriteByte($b); $akis.Flush()
        & $bosalt
        if (-not $hizli) { Start-Sleep -Milliseconds 20 }
    }
    Start-Sleep -Milliseconds 300
    $istemci.Close()
}

$basari = $false
$gonderildi = $Tuslar.Count -eq 0 -and -not $SeriGirdi
$bitis = (Get-Date).AddSeconds($Sure)
while ((Get-Date) -lt $bitis -and -not $surec.HasExited) {
    Start-Sleep -Milliseconds $(if ($EkranAdet -gt 1) { 50 } else { 500 })   # dizi kısa anları da yakalasın
    $okunan = if (Test-Path $seri) { Get-Content $seri -Raw -ErrorAction SilentlyContinue } else { "" }
    if (-not $gonderildi -and $okunan -match "Cekirdek bekliyor") {
        if ($Tuslar.Count) { Tuslari-Gonder $Tuslar }
        if ($SeriGirdi) { Seriye-Gonder $SeriGirdi }
        $gonderildi = $true
        continue
    }
    if ($gonderildi -and $okunan -match [regex]::Escape($Bekle)) {
        $basari = $true
        break
    }
}

if (-not $surec.HasExited) {
    if ($EkranAdet -le 1) { Start-Sleep -Milliseconds 500 }   # son çizimler framebuffer'a düşsün
    Start-Sleep -Seconds $EkranBekle
    if ($EkranAdet -gt 1) {
        # Tek bağlantıdan: Monitor()'ün komut başına 500 ms'si kareleri kaçırır.
        $istemci = New-Object System.Net.Sockets.TcpClient("127.0.0.1", $port)
        $yazici = New-Object System.IO.StreamWriter($istemci.GetStream())
        for ($i = 1; $i -le $EkranAdet; $i++) {
            $yazici.Write("screendump build/test/ekran-$i.png -f png`n"); $yazici.Flush()
            Start-Sleep -Milliseconds 150
        }
        Start-Sleep -Milliseconds 300
        $istemci.Close()
    }
    Monitor "screendump build/test/ekran.png -f png"
    Monitor "quit"
    $surec.WaitForExit(5000) | Out-Null
}

Write-Host "--- seri cikti ---"
# OVMF konsolu seri porta VT100 kaçış dizileriyle yansıtır; okunur hâle getir.
# Boş dosyada Get-Content -Raw $null döner; [string] onu "" yapar, yoksa
# aşağıdaki Matches asıl nedeni ("hiç çıktı yok") istisnayla örter.
$metin = if (Test-Path $seri) { [string](Get-Content $seri -Raw) -replace "\x1b\[[0-9;?]*[A-Za-z]", "" } else { "" }
if (-not $metin) { Write-Host "(seri cikti bos: QEMU yukleyiciye bile gelmedi)" }
Write-Host $metin

# Çekirdek yığın izini çıplak adres olarak verir; burada işlev ve dosya:satır'a
# çeviriyoruz. #0 hatanın tam adresi; diğerleri dönüş adresi, yani call'dan
# SONRAKİ komut: doğru satır için 1 geri bakılır.
$izler = [regex]::Matches($metin, "iz #(\d+) 0x([0-9A-F]{16})")
if ($izler.Count -gt 0) {
    $adresler = foreach ($iz in $izler) {
        # PowerShell büyük UInt64'te aritmetiği sessizce double'a çevirir ve
        # 0xFFFFFFFF8... adresleri bozulur; decimal 64 biti tam taşır.
        $adres = [decimal][Convert]::ToUInt64($iz.Groups[2].Value, 16)
        if ($iz.Groups[1].Value -ne "0") { $adres -= 1 }
        "0x" + ([UInt64]$adres).ToString("x")
    }
    $elf = Join-Path $kok "build\esp\raiden\cekirdek.elf"
    $cozum = & "C:\Program Files\LLVM\bin\llvm-symbolizer.exe" --obj=$elf --pretty-print --no-inlines --relativenames @adresler
    Write-Host "--- yigin izi (sembollestirilmis) ---"
    for ($i = 0; $i -lt $izler.Count; $i++) {
        Write-Host ("  #{0}  {1}" -f $izler[$i].Groups[1].Value, ($cozum | Where-Object { $_ } | Select-Object -Index $i))
    }
}

if ($basari) { Write-Host "BASARILI: '$Bekle' goruldu. Ekran: build\test\ekran.png" -ForegroundColor Green; exit 0 }
Write-Host "BASARISIZ: $Sure sn icinde '$Bekle' gorulmedi." -ForegroundColor Red
exit 1
