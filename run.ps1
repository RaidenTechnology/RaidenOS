# RaidenOS'u QEMU'da açar. Seri çıktı bu terminale düşer; pencereyi kapatınca biter.

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# Her seferinde derle: bir önceki boot-testi -Test derlemesi kalmış olabilir.
& "$PSScriptRoot\build.ps1"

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
        "-machine", "q35", "-m", "512M",
        "-drive", "if=pflash,format=raw,readonly=on,file=`"$ovmf`"",
        "-drive", "format=raw,file=fat:rw:build/esp",
        "-serial", "stdio",
        "-net", "none", "-no-reboot"
    )
    . "$PSScriptRoot\tools\zamanlayici-cozunurlugu.ps1"
    Zamanlayiciyi-Kisma $surec
    $surec.WaitForExit()
} finally {
    [Console]::OutputEncoding = $eski_cikis
    [Console]::InputEncoding = $eski_giris
}
