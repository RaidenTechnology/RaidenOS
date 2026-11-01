# RaidenOS derleme betiği.
# Çıktı (QEMU bu klasörü FAT disk olarak açar):
#   build/esp/EFI/BOOT/BOOTX64.EFI   yükleyici  (C, mingw gcc → PE32+)
#   build/esp/raiden/cekirdek.elf    çekirdek   (C++ + asm, clang → ELF64)

param(
    # Kasıtlı çökme senaryosu (kernel/main.cpp: test_cokmesi). Boş = normal derleme.
    [ValidateSet("", "sayfa", "ud", "bolme", "cift", "panik", "ciftbirak", "ramdisi", "null", "yazkod", "nx", "yigin", "obekcift", "obekuaf", "obektasma", "kesmepanik", "kesmeyok", "isyigini", "gorevpanik")]
    [string]$Test = ""
)

$ErrorActionPreference = "Stop"
$kok = $PSScriptRoot

function Gerekli([string]$arac, [string[]]$adaylar, [string]$ipucu) {
    if (Get-Command $arac -ErrorAction SilentlyContinue) { return }
    foreach ($aday in $adaylar) {
        if (Test-Path "$aday\$arac.exe") { $env:PATH = "$aday;$env:PATH"; return }
    }
    throw "$arac bulunamadi. $ipucu"
}

# w64devkit: bin/ PATH'te olmazsa gcc kendi assembler'ını ('as') bulamaz.
Gerekli "gcc" @("$env:USERPROFILE\tools\w64devkit\bin", "C:\w64devkit\bin") "w64devkit'i kur."
Gerekli "clang" @("C:\Program Files\LLVM\bin") "winget install LLVM.LLVM"

# ---- Yükleyici ------------------------------------------------------------

$efi_klasoru = Join-Path $kok "build\esp\EFI\BOOT"
New-Item -ItemType Directory -Force $efi_klasoru | Out-Null

# UEFI uygulaması = PE32+ alt sistem 10. mingw gcc PE ürettiği için ek araç gerekmez.
$yukleyici_bayraklari = @(
    "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror",
    "-ffreestanding",                       # libc yok, main yok
    "-fno-stack-protector", "-fno-stack-check",
    "-mno-stack-arg-probe",                 # ___chkstk_ms çağrısı üretme
    "-mno-red-zone",                        # firmware kesmeleri yığının altını ezebilir
    "-fno-asynchronous-unwind-tables",
    "-fno-tree-loop-distribute-patterns",   # memset'in içini memset çağrısına çevirme
    "-fshort-wchar",
    "-nostdlib",
    "-Wl,--subsystem,10",                   # EFI application
    "-Wl,--dynamicbase",                    # .reloc bölümü: firmware imajı her adrese yükleyebilsin
    "-e", "efi_main"
)

& gcc @yukleyici_bayraklari -o (Join-Path $efi_klasoru "BOOTX64.EFI") (Join-Path $kok "boot\main.c")
if ($LASTEXITCODE -ne 0) { throw "Yukleyici derlenemedi." }
Write-Host "Tamam: build\esp\EFI\BOOT\BOOTX64.EFI" -ForegroundColor Cyan

# ---- Çekirdek -------------------------------------------------------------

$nesne_klasoru = Join-Path $kok "build\kernel"
$cekirdek_klasoru = Join-Path $kok "build\esp\raiden"
New-Item -ItemType Directory -Force $nesne_klasoru, $cekirdek_klasoru | Out-Null
# Yükleyicinin çözünürlük isteği (run.ps1 yazar). Her derleme siler: testler
# firmware'in varsayılan modunda (1280x800) açılsın.
Remove-Item (Join-Path $cekirdek_klasoru "ekran.txt") -ErrorAction SilentlyContinue

$ortak = @(
    "--target=x86_64-unknown-none-elf",
    "-ffreestanding", "-nostdlib",
    "-O2", "-g", "-Wall", "-Wextra", "-Werror",
    "-mcmodel=kernel",                      # adresler son 2 GiB'ta: 32 bit işaretli yer değiştirme
    "-fno-pic", "-fno-pie",
    "-mno-red-zone",                        # kesme yığının altındaki 128 baytı ezer
    "-mgeneral-regs-only",                  # SSE/FPU yok: kesmede o durumu henüz saklamıyoruz
    "-fno-stack-protector",
    "-fno-asynchronous-unwind-tables",
    "-fno-omit-frame-pointer",              # çökme dökümünde rbp zinciriyle yığın izi
    "-fno-optimize-sibling-calls",          # son çağrı jmp'ye dönüşüp çerçeve izden kaybolmasın
    "-mllvm", "-enable-shrink-wrap=false"   # çerçeve kurulumu yavaş dala taşınmasın: hızlı
                                            # yolda kesilen işlevin çağıranı izden düşüyordu
)
# ToUpper() Türkçe yerelde "cift" → "CİFT" (noktalı İ) yapar ve makro adı bozulur.
if ($Test) { $ortak += "-DRAIDEN_TEST_$($Test.ToUpperInvariant())" }
$cpp_bayraklari = $ortak + @(
    "-std=c++20",
    "-fno-exceptions", "-fno-rtti",         # çekirdek çekirdeğinde ikisi de yok (VM Faz 2'de ayrı)
    "-fno-threadsafe-statics"               # __cxa_guard_* çağrısı üretme
)

$nesneler = @()
foreach ($kaynak in Get-ChildItem (Join-Path $kok "kernel") -Recurse -Include *.cpp, *.S) {
    $goreli = $kaynak.FullName.Substring($kok.Length + 1)
    $nesne = Join-Path $nesne_klasoru (($goreli -replace '[\\/]', '_') + ".o")
    if ($kaynak.Extension -eq ".S") {
        & clang @ortak -c $kaynak.FullName -o $nesne
    } else {
        & clang++ @cpp_bayraklari -c $kaynak.FullName -o $nesne
    }
    if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: $goreli" }
    $nesneler += $nesne
}

$cekirdek = Join-Path $cekirdek_klasoru "cekirdek.elf"
& ld.lld -T (Join-Path $kok "kernel\linker.ld") -nostdlib -static `
    -z max-page-size=0x1000 --no-undefined `
    -o $cekirdek @nesneler
if ($LASTEXITCODE -ne 0) { throw "Cekirdek baglanamadi." }
Write-Host "Tamam: build\esp\raiden\cekirdek.elf" -ForegroundColor Cyan
