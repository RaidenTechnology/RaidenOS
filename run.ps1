# RaidenOS'u QEMU'da açar. Seri çıktı bu terminale düşer; pencereyi kapatınca biter.
#
#   ./run.ps1                          # çözünürlük bu ekrana göre
#   ./run.ps1 -Cozunurluk 1920x1080    # bu kutuya sığan en büyük mod
#   ./run.ps1 -AirBlade                # bilgisayarın 8443'ü konuktaki AirBlade'e gider (aynı ağdaki telefon için)
#   ./run.ps1 -Bellek 8G               # RAM; ayarlar.json'a yazilir, sonraki acilislar da 8G
#   ./run.ps1 -Disk 2G                 # kalici disk buyutulur (dosyalar korunur, kucultulmez)
#   ./run.ps1 -Cekirdek 8              # islemci cekirdegi
#   ./run.ps1 -Hizlandirici tcg        # otomatik: varsa WHPX (donanim), yoksa tcg (yazilim taklidi)
#   ./run.ps1 -Ayarlar                 # ayarlari gosterir, acmaz
#   ./run.ps1 -Kart COM3               # ESP32 gibi bir kart COM2 olur: calistir +kart kart sor ping

param(
    [string]$Cozunurluk = "",
    [switch]$AirBlade,
    [string]$Bellek = "",
    [string]$Disk = "",
    [int]$Cekirdek = 0,
    [ValidateSet("", "otomatik", "whpx", "tcg")]
    [string]$Hizlandirici = "",
    [switch]$Ayarlar,
    [ValidatePattern("^(|COM[0-9]+)$")]
    [string]$Kart = ""
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# Ayarlar: varsayilan 4G RAM, 256M disk, 4 cekirdek. Verilen deger dogrulanir ve kalici olur.
function Boyut-MiB([string]$metin, [string]$ne) {
    if ($metin -cnotmatch '^\s*(\d+)\s*([MmGg])[Bb]?\s*$') { throw "$ne gecersiz: '$metin' (ornek: 4G, 512M)" }
    $n = [int64]$Matches[1]
    if ($Matches[2] -in 'G', 'g') { $n * 1024 } else { $n }
}
function MiB-Yazi([int64]$mib) { if ($mib % 1024 -eq 0) { "$($mib / 1024)G" } else { "${mib}M" } }

$ayar_dosyasi = "$PSScriptRoot\ayarlar.json"
$ayar = @{ Bellek = "4G"; Disk = "256M"; Cekirdek = 4; Hizlandirici = "otomatik" }
if (Test-Path $ayar_dosyasi) {
    try {
        $okunan = Get-Content $ayar_dosyasi -Raw | ConvertFrom-Json
        foreach ($k in "Bellek", "Disk", "Cekirdek", "Hizlandirici") { if ($null -ne $okunan.$k) { $ayar[$k] = $okunan.$k } }
    } catch { Write-Warning "ayarlar.json okunamadi, varsayilanlar kullaniliyor: $($_.Exception.Message)" }
}
$degisti = $false
if ($Bellek) { $ayar.Bellek = $Bellek; $degisti = $true }
if ($Disk) { $ayar.Disk = $Disk; $degisti = $true }
if ($Cekirdek) { $ayar.Cekirdek = $Cekirdek; $degisti = $true }
if ($Hizlandirici) { $ayar.Hizlandirici = $Hizlandirici; $degisti = $true }
if ($ayar.Hizlandirici -notin "otomatik", "whpx", "tcg") { throw "Hizlandirici gecersiz: '$($ayar.Hizlandirici)' (otomatik, whpx, tcg)" }

$ram_mib = Boyut-MiB "$($ayar.Bellek)" "Bellek"
$disk_mib = Boyut-MiB "$($ayar.Disk)" "Disk"
$cekirdek_sayisi = [int]$ayar.Cekirdek
$ev_ram_mib = [int64]((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1MB)
$ev_cekirdek = [Environment]::ProcessorCount
if ($ram_mib -lt 256) { throw "Bellek en az 256M olmali" }
if ($ram_mib -gt $ev_ram_mib - 2048) { throw "Bellek en cok $(MiB-Yazi ($ev_ram_mib - 2048)) olabilir (bu bilgisayarda $(MiB-Yazi $ev_ram_mib) RAM var, 2G Windows'a kalir)" }
if ($disk_mib -lt 64) { throw "Disk en az 64M olmali" }
if ($disk_mib -gt 1024 * 1024) { throw "Disk en cok 1024G olabilir" }
$azami_cekirdek = [Math]::Min($ev_cekirdek, 8)
if ($cekirdek_sayisi -lt 1 -or $cekirdek_sayisi -gt $azami_cekirdek) { throw "Cekirdek 1 ile $azami_cekirdek arasinda olmali (RaidenOS en cok 8 cekirdek kullanir)" }
$ayar.Bellek = MiB-Yazi $ram_mib
$ayar.Disk = MiB-Yazi $disk_mib
$ayar.Cekirdek = $cekirdek_sayisi
if ($degisti) { $ayar | ConvertTo-Json | Set-Content $ayar_dosyasi -Encoding UTF8 }

# Kalici disk: yoksa bicimlenir; ayar buyuduyse yerinde buyutulur. Sistemde /disk olarak gorunur.
. "$PSScriptRoot\tools\fat32.ps1"
$disk_imaji = "$PSScriptRoot\build\disk.img"
$disk_simdi = if (Test-Path $disk_imaji) { [int64]((Get-Item $disk_imaji).Length / 1MB) } else { 0 }
$disk_gereken = [Math]::Max(0, $disk_mib - $disk_simdi) * 1MB
$ev_bos = (Get-PSDrive ($PSScriptRoot.Substring(0, 1))).Free
if ($disk_gereken -gt 0 -and $disk_gereken + 1GB -gt $ev_bos) { throw "Disk icin bilgisayarda yer yok: $(MiB-Yazi ($disk_gereken / 1MB)) gerekiyor, $([int64]($ev_bos / 1MB))M bos" }

Write-Host ("Ayarlar   : bellek {0}, disk {1}, {2} cekirdek, hizlandirici {3}  (degistirmek icin: ./run.ps1 -Bellek 8G -Disk 2G -Cekirdek 8 -Hizlandirici otomatik)" -f $ayar.Bellek, $ayar.Disk, $ayar.Cekirdek, $ayar.Hizlandirici) -ForegroundColor Cyan
if ($Ayarlar) { return }

if (-not (Test-Path $disk_imaji)) {
    New-Item -ItemType Directory -Force (Split-Path $disk_imaji) | Out-Null
    Fat32-Bicimle $disk_imaji $disk_mib $(if ($disk_mib -ge 1024) { 8 } else { 2 })
} elseif ($disk_mib -gt $disk_simdi) {
    Write-Host "Disk $(MiB-Yazi $disk_simdi) -> $(MiB-Yazi $disk_mib) buyutuluyor, dosyalar korunur..." -ForegroundColor Cyan
    Fat32-Buyut $disk_imaji $disk_mib
} elseif ($disk_mib -lt $disk_simdi) {
    Write-Warning "Disk kucultulmez: imaj $(MiB-Yazi $disk_simdi), ayar $(MiB-Yazi $disk_mib). Imaj oldugu gibi kullaniliyor."
}

# Her seferinde derle: bir önceki boot-testi -Test derlemesi kalmış olabilir.
& "$PSScriptRoot\build.ps1"

# Pencere ekrana sığsın ve ekranın oranında açılsın (tools/pencere.ps1).
# Yükleyici bu kutuya sığan, oranı en yakın GOP modunu seçer (boot/main.c).
. "$PSScriptRoot\tools\pencere.ps1"
if (-not $Cozunurluk) { $Cozunurluk = Ekran-Kutusu }
[IO.File]::WriteAllText("$PSScriptRoot\build\esp\raiden\ekran.txt", $Cozunurluk)
Write-Host "Ekran kutusu: $Cozunurluk" -ForegroundColor Cyan

$qemu = Get-Command qemu-system-x86_64 -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $qemu -and (Test-Path "C:\Program Files\qemu\qemu-system-x86_64.exe")) {
    $qemu = "C:\Program Files\qemu\qemu-system-x86_64.exe"
}
if (-not $qemu) { throw "QEMU bulunamadi: winget install SoftwareFreedomConservancy.QEMU" }

# WHPX: konuk dogrudan islemcide kosar (tcg her komutu yazilimla taklit eder, ~10 kat yavas).
# WHPX'te -cpu max OVMF'yi dusurur (MSR 0x3A); qemu64'e SMEP/SMAP/UMIP ve RDRAND/RDSEED eklenir.
$hiz = $ayar.Hizlandirici
if ($hiz -eq "otomatik") {
    $whpx_var = @(& $qemu -accel help 2>$null) -contains "whpx" -and (Get-CimInstance Win32_ComputerSystem).HypervisorPresent
    $hiz = if ($whpx_var) { "whpx" } else { "tcg" }
}

# QEMU'nun Windows paketi OVMF'yi (UEFI firmware) share/ altında getirir.
$ovmf = Join-Path (Split-Path $qemu) "share\edk2-x86_64-code.fd"
if (-not (Test-Path $ovmf)) { throw "OVMF bulunamadi: $ovmf" }

# Çekirdek UTF-8 yazar ve okur (ğ = C4 9F). Konsolun kod sayfası (Türkçe
# Windows'ta 857) kalırsa Türkçe harfler bozuk görünür; çıkışta geri alınır.
$eski_cikis = [Console]::OutputEncoding
$eski_giris = [Console]::InputEncoding
[Console]::OutputEncoding = [Text.Encoding]::UTF8
[Console]::InputEncoding = [Text.Encoding]::UTF8

# -NoNewWindow: QEMU bu konsolu paylaşır, -serial stdio buraya yazar ve
# buradan okur (konsolu ham kipe alır: yankıyı çekirdek yapar). Ctrl-C
# QEMU'yu kapatır.
# Süreç tutamacı gerekiyor: Windows'un zamanlayıcı kısıtlamasını kaldırmak için.
function Qemu-Baslat([string]$hiz) {
    $islemci = if ($hiz -eq "whpx") { "qemu64,-svm,+smep,+smap,+umip,+rdrand,+rdseed" } else { "max" }
    Write-Host "Hizlandirici: $hiz (islemci $islemci)" -ForegroundColor Cyan
    Start-Process $qemu -NoNewWindow -PassThru -ArgumentList (@(
        # max: SMEP/SMAP/UMIP ve RDSEED/RDRAND açık; yoksa üreteç zayıf kaynağa düşer.
        "-machine", "q35", "-accel", $hiz, "-cpu", $islemci, "-m", "$($ram_mib)M", "-smp", "$cekirdek_sayisi",
        "-drive", "if=pflash,format=raw,readonly=on,file=`"$ovmf`"",
        "-drive", "format=raw,file=fat:rw:build/esp",
        "-serial", "stdio",
        # RTC ev sahibinin yerel saatini verir (Windows gibi), gezgindeki tarihler yerel saattir
        "-rtc", "base=localtime",
        # zoom-to-fit: pencere büyütülünce/küçültülünce görüntü oranını
        # koruyarak ölçeklenir.
        "-display", "gtk,zoom-to-fit=on",
        "-netdev", $(if ($AirBlade) { "user,id=n0,hostfwd=tcp::8443-:8443" } else { "user,id=n0" }), "-device", "virtio-net-pci,netdev=n0",
        "-drive", "if=none,id=d0,format=raw,file=build/disk.img", "-device", "virtio-blk-pci,drive=d0",
        "-no-reboot"
    ) + $(if ($Kart) { @("-serial", $Kart) } else { @() }))
}
try {
    $surec = Qemu-Baslat $hiz
    if ($hiz -eq "whpx" -and $surec.WaitForExit(3000) -and $surec.ExitCode -ne 0) {
        Write-Warning "WHPX ile acilamadi (cikis $($surec.ExitCode)); tcg ile aciliyor. Kalici: ./run.ps1 -Hizlandirici tcg"
        $surec = Qemu-Baslat "tcg"
    }
    . "$PSScriptRoot\tools\zamanlayici-cozunurlugu.ps1"
    Zamanlayiciyi-Kisma $surec
    Pencereyi-Yerlestir $surec $Cozunurluk
    $surec.WaitForExit()
} finally {
    [Console]::OutputEncoding = $eski_cikis
    [Console]::InputEncoding = $eski_giris
}
