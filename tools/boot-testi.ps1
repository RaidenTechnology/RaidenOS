# Pencere açmadan RaidenOS'u başlatır, seri çıktıda beklenen metni arar ve
# ekran görüntüsü alır. Her fazın kilometre taşı buradan doğrulanacak.
#
#   ./tools/boot-testi.ps1                      # varsayılan: yükleyicinin son satırı
#   ./tools/boot-testi.ps1 -Bekle "ayakta" -Sure 20

param(
    [string]$Bekle = "Sistem bekliyor",
    [int]$Sure = 30
)

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot
Set-Location $kok

& "$kok\build.ps1"

$qemu = "C:\Program Files\qemu\qemu-system-x86_64.exe"
$ovmf = "C:\Program Files\qemu\share\edk2-x86_64-code.fd"
$test = Join-Path $kok "build\test"
New-Item -ItemType Directory -Force $test | Out-Null
$seri = Join-Path $test "seri.log"
$ekran = Join-Path $test "ekran.png"
Remove-Item $seri, $ekran -ErrorAction SilentlyContinue

$port = 4455
$surec = Start-Process $qemu -PassThru -WindowStyle Hidden -ArgumentList @(
    "-machine", "q35", "-m", "512M",
    "-drive", "if=pflash,format=raw,readonly=on,file=`"$ovmf`"",
    "-drive", "format=raw,file=fat:rw:build/esp",
    "-display", "none",
    "-serial", "file:build/test/seri.log",
    "-monitor", "tcp:127.0.0.1:${port},server,nowait",
    "-net", "none", "-no-reboot"
)

function Monitor([string]$komut) {
    $istemci = New-Object System.Net.Sockets.TcpClient("127.0.0.1", $port)
    $akis = $istemci.GetStream()
    $yazici = New-Object System.IO.StreamWriter($akis)
    $yazici.Write("$komut`n"); $yazici.Flush()
    Start-Sleep -Milliseconds 500
    $istemci.Close()
}

$basari = $false
$bitis = (Get-Date).AddSeconds($Sure)
while ((Get-Date) -lt $bitis -and -not $surec.HasExited) {
    Start-Sleep -Milliseconds 500
    if ((Test-Path $seri) -and ((Get-Content $seri -Raw -ErrorAction SilentlyContinue) -match [regex]::Escape($Bekle))) {
        $basari = $true
        break
    }
}

if (-not $surec.HasExited) {
    Start-Sleep -Milliseconds 500          # son çizimlerin framebuffer'a düşmesi için
    Monitor "screendump build/test/ekran.png -f png"
    Monitor "quit"
    $surec.WaitForExit(5000) | Out-Null
}

Write-Host "--- seri cikti ---"
# OVMF konsolu seri porta VT100 kaçış dizileriyle yansıtır; okunur hâle getir.
if (Test-Path $seri) { (Get-Content $seri -Raw) -replace "\x1b\[[0-9;?]*[A-Za-z]", "" | Write-Host }

if ($basari) { Write-Host "BASARILI: '$Bekle' goruldu. Ekran: build\test\ekran.png" -ForegroundColor Green; exit 0 }
Write-Host "BASARISIZ: $Sure sn icinde '$Bekle' gorulmedi." -ForegroundColor Red
exit 1
