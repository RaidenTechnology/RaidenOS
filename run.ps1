# RaidenOS'u QEMU'da açar. Seri çıktı bu terminale düşer; pencereyi kapatınca biter.
#
#   ./run.ps1                          # çözünürlük bu ekrana göre
#   ./run.ps1 -Cozunurluk 1920x1080    # bu kutuya sığan en büyük mod
#   ./run.ps1 -AirBlade                # bilgisayarın 8443'ü konuktaki AirBlade'e gider (aynı ağdaki telefon için)

param(
    [string]$Cozunurluk = "",
    [switch]$AirBlade
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# Her seferinde derle: bir önceki boot-testi -Test derlemesi kalmış olabilir.
& "$PSScriptRoot\build.ps1"

# Kalıcı disk: yoksa bir kez biçimlenir, var olana asla dokunulmaz. Sistemde /disk olarak görünür.
. "$PSScriptRoot\tools\fat32.ps1"
$disk_imaji = "$PSScriptRoot\build\disk.img"
if (-not (Test-Path $disk_imaji)) { Fat32-Bicimle $disk_imaji 256 2 }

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
try {
    $surec = Start-Process $qemu -NoNewWindow -PassThru -ArgumentList @(
        # max: SMEP/SMAP/UMIP ve RDSEED/RDRAND açık; yoksa üreteç zayıf kaynağa düşer.
        "-machine", "q35", "-cpu", "max", "-m", "512M", "-smp", "4",
        "-drive", "if=pflash,format=raw,readonly=on,file=`"$ovmf`"",
        "-drive", "format=raw,file=fat:rw:build/esp",
        "-serial", "stdio",
        # zoom-to-fit: pencere büyütülünce/küçültülünce görüntü oranını
        # koruyarak ölçeklenir.
        "-display", "gtk,zoom-to-fit=on",
        "-netdev", $(if ($AirBlade) { "user,id=n0,hostfwd=tcp::8443-:8443" } else { "user,id=n0" }), "-device", "virtio-net-pci,netdev=n0",
        "-drive", "if=none,id=d0,format=raw,file=build/disk.img", "-device", "virtio-blk-pci,drive=d0",
        "-no-reboot"
    )
    . "$PSScriptRoot\tools\zamanlayici-cozunurlugu.ps1"
    Zamanlayiciyi-Kisma $surec
    Pencereyi-Yerlestir $surec $Cozunurluk
    $surec.WaitForExit()
} finally {
    [Console]::OutputEncoding = $eski_cikis
    [Console]::InputEncoding = $eski_giris
}
