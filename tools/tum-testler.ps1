# Bütün açılış ve çökme senaryolarını sırayla koşar; her biri için seri
# çıktıda o senaryoya ÖZGÜ metni arar. "Sistem durduruldu" tek başına yetmez:
# yanlış sebeple çöken bir test de onu basar.
#
#   ./tools/tum-testler.ps1
#   ./tools/tum-testler.ps1 -Yalniz yigin,nx

param([string[]]$Yalniz = @())

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot

# Ad, -Test değeri, bellek, beklenen metin (hepsi aynı çıktıda geçmeli).
$senaryolar = @(
    @{ Ad = "normal";    Test = "";          Bellek = "512M"; Bekle = @("pmm oz sinama:", "obek oz sinama:", "Zamanlayici sinamasi:", "Cekirdek bekliyor") }
    @{ Ad = "bellek6g";  Test = "";          Bellek = "6G";   Bekle = @("4 GiB ustunden", "pmm oz sinama:", "obek oz sinama:", "Zamanlayici sinamasi:", "Cekirdek bekliyor") }
    @{ Ad = "sayfa";     Test = "sayfa";     Bellek = "512M"; Bekle = @("Sayfa hatasi (#PF)", "sayfa yok, yazma, cekirdek") }
    @{ Ad = "ud";        Test = "ud";        Bellek = "512M"; Bekle = @("Gecersiz komut (#UD)") }
    @{ Ad = "bolme";     Test = "bolme";     Bellek = "512M"; Bekle = @("Bolme hatasi (#DE)") }
    @{ Ad = "cift";      Test = "cift";      Bellek = "512M"; Bekle = @("Cift hata (#DF)") }
    @{ Ad = "panik";     Test = "panik";     Bellek = "512M"; Bekle = @("Panik    : kasitli panik testi") }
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
)
if ($Yalniz.Count) { $senaryolar = $senaryolar | Where-Object { $Yalniz -contains $_.Ad } }

$sonuclar = foreach ($s in $senaryolar) {
    $gunluk = Join-Path $kok "build\test-$($s.Ad).log"
    Remove-Item (Join-Path $kok "build\test\seri.log") -ErrorAction SilentlyContinue
    try {
        & "$kok\tools\boot-testi.ps1" -Test $s.Test -Bellek $s.Bellek *> $gunluk
        $acilis = $LASTEXITCODE -eq 0
    } catch {
        # Derleme hatası boot-testi'ni istisnayla keser; diğer senaryolar sürsün.
        "$_" | Add-Content $gunluk
        $acilis = $false
    }
    # Seri çıktı + günlük: günlükte sembolleştirilmiş yığın izi (işlev adları) da var.
    $metin = "$(Get-Content (Join-Path $kok "build\test\seri.log") -Raw -ErrorAction SilentlyContinue)`n$(Get-Content $gunluk -Raw -ErrorAction SilentlyContinue)"
    $eksik = @($s.Bekle | Where-Object { -not $metin -or -not $metin.Contains($_) })
    $gecti = $acilis -and $eksik.Count -eq 0
    $renk = if ($gecti) { "Green" } else { "Red" }
    $not = if ($gecti) { "" } elseif (-not $acilis) { "  (bitis metni gelmedi)" } else { "  (eksik: $($eksik -join ' | '))" }
    Write-Host ("{0,-10} {1}{2}" -f $s.Ad, $(if ($gecti) { "GECTI" } else { "KALDI" }), $not) -ForegroundColor $renk
    [pscustomobject]@{ Ad = $s.Ad; Gecti = $gecti }
}

# Son derleme bir test derlemesi olabilir; çalışma alanını normal imajla bırak.
& "$kok\build.ps1" *> $null

$gecen = @($sonuclar | Where-Object Gecti).Count
Write-Host "$gecen/$(@($sonuclar).Count) senaryo gecti. Ayrintilar: build\test-<ad>.log"
if ($gecen -ne @($sonuclar).Count) { exit 1 }
