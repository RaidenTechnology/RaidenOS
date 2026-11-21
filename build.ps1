# RaidenOS derleme betiği.
# Çıktı (QEMU bu klasörü FAT disk olarak açar):
#   build/esp/EFI/BOOT/BOOTX64.EFI   yükleyici  (C, mingw gcc → PE32+)
#   build/esp/raiden/cekirdek.elf    çekirdek   (C++ + asm, clang → ELF64)

param(
    # Kasıtlı çökme senaryosu (kernel/main.cpp: test_cokmesi). Boş = normal derleme.
    [ValidateSet("", "sayfa", "ud", "bolme", "cift", "panik", "derin", "tamponsuz", "ciftbirak", "ramdisi", "null", "yazkod", "nx", "yigin", "obekcift", "obekuaf", "obektasma", "kesmepanik", "kesmeyok", "isyigini", "gorevpanik", "yazimpanik", "gsbozuk", "kilitiki")]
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
Gerekli "rustc" @("$env:USERPROFILE\.cargo\bin") "rustup kur; rustup target add x86_64-unknown-none"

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

# Root parolasi: yalnizca tuzlu ozeti imaja girer, duz metin hicbir dosyaya yazilmaz. Tuz bir kez
# uretilir, build/ altinda kalir. Parola kalici ortam degiskeninden: testler de ayni yerden okur.
$uretilen = Join-Path $kok "build\uretilen"
New-Item -ItemType Directory -Force $uretilen | Out-Null
$root_varsayilan = -not $env:RAIDEN_ROOT_PAROLA
$root_parola = if ($root_varsayilan) { "raiden" } else { $env:RAIDEN_ROOT_PAROLA }
if ($root_parola.Length -gt 512) { throw "Root parolasi en cok 512 karakter olabilir." }
$tuz_dosyasi = Join-Path $uretilen "root_tuz.bin"
if (-not (Test-Path $tuz_dosyasi)) {
    $yeni_tuz = New-Object byte[] 16
    [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($yeni_tuz)
    [IO.File]::WriteAllBytes($tuz_dosyasi, $yeni_tuz)
}
$root_tuz = [IO.File]::ReadAllBytes($tuz_dosyasi)
$root_yineleme = 100000
$turetici = [Security.Cryptography.Rfc2898DeriveBytes]::new([Text.Encoding]::UTF8.GetBytes($root_parola), $root_tuz, $root_yineleme, [Security.Cryptography.HashAlgorithmName]::SHA256)
$root_ozet = $turetici.GetBytes(32)
$turetici.Dispose()
$dizi = { param($b) ($b | ForEach-Object { "0x{0:x2}" -f $_ }) -join ", " }
[IO.File]::WriteAllText((Join-Path $uretilen "root_parola.inc"), @"
// build.ps1 uretti.
constexpr unsigned char ROOT_TUZ[] = {$(& $dizi $root_tuz)};
constexpr unsigned char ROOT_OZET[] = {$(& $dizi $root_ozet)};
constexpr unsigned ROOT_YINELEME = $root_yineleme;
constexpr bool ROOT_VARSAYILAN = $($root_varsayilan.ToString().ToLowerInvariant());
"@)
if ($root_varsayilan) { Write-Host "Root parolasi: varsayilan (RAIDEN_ROOT_PAROLA ile degisir)" -ForegroundColor Yellow }

$cpp_bayraklari = $ortak + @(
    "-I", $uretilen,
    "-std=c++20",
    "-fno-exceptions", "-fno-rtti",         # çekirdek çekirdeğinde ikisi de yok (VM Faz 2'de ayrı)
    "-fno-threadsafe-statics"               # __cxa_guard_* çağrısı üretme
)

# ---- Kullanıcı programları --------------------------------------------------
# Her user/programlar/*.cpp kendi ELF'i olur; çekirdek imajına gömülür (dosya
# sistemi gelene dek). Çekirdekten farklı olarak SSE açık, adresler alt yarıda.

$kullanici_klasoru = Join-Path $kok "build\user"
New-Item -ItemType Directory -Force $kullanici_klasoru | Out-Null
$kullanici_bayraklari = @(
    "--target=x86_64-unknown-none-elf",
    "-ffreestanding", "-nostdlib", "-std=c++20",
    "-O2", "-Wall", "-Wextra", "-Werror",
    "-fno-pic", "-fno-pie", "-fno-stack-protector",
    "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
    "-fno-asynchronous-unwind-tables"
)
# user/programlar_cxx: istisna ve RTTI açık, std user/std'den, büyük yığın. Çözücünün
# tabloları olmayan bir kareden istisna geçemez: runtime de bunlarla derlenir.
$cxx_bayraklari = @(
    "--target=x86_64-unknown-none-elf",
    "-ffreestanding", "-nostdlib", "-nostdinc++", "-std=c++20",
    "-isystem", (Join-Path $kok "user\std"),
    "-O2", "-Wall", "-Wextra", "-Werror",
    "-fno-pic", "-fno-pie", "-fno-stack-protector",
    "-fexceptions", "-frtti", "-fno-threadsafe-statics"
)
$rt_nesneleri = @()
foreach ($kaynak in Get-ChildItem (Join-Path $kok "user\rt") -Include *.cpp, *.S -Recurse) {
    $nesne = Join-Path $kullanici_klasoru "rt_$($kaynak.Name).o"
    & clang++ @kullanici_bayraklari -c $kaynak.FullName -o $nesne
    if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: $($kaynak.Name)" }
    $rt_nesneleri += $nesne
}
$cxx_nesneleri = @()
foreach ($kaynak in Get-ChildItem (Join-Path $kok "user\cxx") -Include *.cpp, *.S -Recurse) {
    $nesne = Join-Path $kullanici_klasoru "cxx_$($kaynak.Name).o"
    & clang++ @cxx_bayraklari -c $kaynak.FullName -o $nesne
    if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: $($kaynak.Name)" }
    $cxx_nesneleri += $nesne
}
# RaidenScript: user/rs/src upstream'in değiştirilmemiş kopyası, uyarıları bizim işimiz değil.
# Yavaş derlenir ve test derlemelerinde değişmez: kaynağı ve başlıkları eskiyse yeniden.
$rs_bayraklari = @($cxx_bayraklari | Where-Object { $_ -ne "-Werror" }) + @("-Wno-unused-private-field")
$rs_bagimli = @(Get-ChildItem (Join-Path $kok "user\std") -File) + @(Get-ChildItem (Join-Path $kok "user\rs\src") -Filter *.hpp)
$rs_bagimli_son = ($rs_bagimli | Measure-Object LastWriteTimeUtc -Maximum).Maximum
$rs_nesneleri = @()
foreach ($kaynak in @(Get-ChildItem (Join-Path $kok "user\rs\src") -Filter *.cpp)) {
    $nesne = Join-Path $kullanici_klasoru "rs_$($kaynak.BaseName).o"
    $rs_nesneleri += $nesne
    if ((Test-Path $nesne) -and (Get-Item $nesne).LastWriteTimeUtc -gt $kaynak.LastWriteTimeUtc -and (Get-Item $nesne).LastWriteTimeUtc -gt $rs_bagimli_son) { continue }
    & clang++ @rs_bayraklari -c $kaynak.FullName -o $nesne
    if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: $($kaynak.Name)" }
}

# RAM diskin salt okunur tohumu: çekirdek açılışta bu tablodan düğüm kurar, kopyalamaz.
$dosya_satirlari = @("    .section .rodata", "    .global gomulu_dosya_tablosu", "    .balign 8", "gomulu_dosya_tablosu:")
$dosya_veri = @()
$dosya_sira = 0
foreach ($kaynak in @(Get-ChildItem (Join-Path $kok "user\rs\examples") -Filter *.rai) + @(Get-ChildItem (Join-Path $kok "user\rs\testler") -Filter *.rai) + @(Get-ChildItem (Join-Path $kok "user\rs\os_testler") -Filter *.rai) + @(Get-ChildItem (Join-Path $kok "user\rs\araclar") -Filter *.rai)) {
    $dosya_satirlari += "    .quad dad_$dosya_sira, dveri_$dosya_sira, dveri_$($dosya_sira)_son"
    $dosya_dizin = if ($kaynak.Directory.Name -eq "araclar") { "bin" } else { "betik" }
    $dosya_veri += "dad_${dosya_sira}: .asciz `"/$dosya_dizin/$($kaynak.Name)`""
    $dosya_veri += "dveri_${dosya_sira}: .incbin `"$($kaynak.FullName -replace '\\', '/')`""
    $dosya_veri += "dveri_$($dosya_sira)_son:"
    $dosya_sira++
}
$dosya_satirlari += "    .quad 0, 0, 0"
$dosya_kaynak = Join-Path $kullanici_klasoru "gomulu_dosyalar.S"
[IO.File]::WriteAllText($dosya_kaynak, (($dosya_satirlari + $dosya_veri) -join "`n") + "`n")
$dosya_nesne = Join-Path $nesne_klasoru "gomulu_dosyalar.o"
& clang @ortak -c $dosya_kaynak -o $dosya_nesne
if ($LASTEXITCODE -ne 0) { throw "Gomulu dosyalar derlenemedi." }

$gomulu = @("    .section .rodata", "    .global gomulu_elf_tablosu", "    .balign 8", "gomulu_elf_tablosu:")
$gomulu_veri = @()
# Aynı baytlar RAM diskte de görünsün: /prog/<ad>, kopya yok.
$prog = @("    .global gomulu_prog_tablosu", "    .balign 8", "gomulu_prog_tablosu:")
$sira = 0
$programlar = @(Get-ChildItem (Join-Path $kok "user\programlar") -Filter *.cpp | ForEach-Object { @{ Kaynak = $_; Bayrak = $kullanici_bayraklari; Bagla = @($rt_nesneleri) } })
$programlar += @(Get-ChildItem (Join-Path $kok "user\programlar_cxx") -Filter *.cpp | ForEach-Object { @{ Kaynak = $_; Bayrak = $cxx_bayraklari; Bagla = @("--eh-frame-hdr") + $rt_nesneleri + $cxx_nesneleri } })
$programlar += @{ Kaynak = (Get-Item (Join-Path $kok "user\rs\rs.cpp")); Bayrak = $rs_bayraklari; Bagla = @("--eh-frame-hdr") + $rt_nesneleri + $cxx_nesneleri + $rs_nesneleri }
foreach ($program in $programlar) {
    $kaynak = $program.Kaynak
    $nesne = Join-Path $kullanici_klasoru "$($kaynak.BaseName).o"
    $elf = Join-Path $kullanici_klasoru "$($kaynak.BaseName).elf"
    $bayrak = $program.Bayrak
    $bagla = $program.Bagla
    & clang++ @bayrak -c $kaynak.FullName -o $nesne
    if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: $($kaynak.Name)" }
    & ld.lld -T (Join-Path $kok "user\kullanici.ld") -nostdlib -static -z max-page-size=0x1000 --no-undefined -o $elf @bagla $nesne
    if ($LASTEXITCODE -ne 0) { throw "Baglanamadi: $($kaynak.Name)" }
    $gomulu += "    .quad ad_$sira, veri_$sira, veri_$($sira)_son"
    $gomulu_veri += "ad_${sira}: .asciz `"$($kaynak.BaseName)`""
    $gomulu_veri += "yol_${sira}: .asciz `"/prog/$($kaynak.BaseName)`""
    $prog += "    .quad yol_$sira, veri_$sira, veri_$($sira)_son"
    $gomulu_veri += "veri_${sira}: .incbin `"$($elf -replace '\\', '/')`""
    $gomulu_veri += "veri_$($sira)_son:"
    $sira++
}
$gomulu += "    .quad 0, 0, 0"
$prog += "    .quad 0, 0, 0"
$gomulu_dosya = Join-Path $kullanici_klasoru "gomulu.S"
[IO.File]::WriteAllText($gomulu_dosya, (($gomulu + $prog + $gomulu_veri) -join "`n") + "`n")

$nesneler = @()
$gomulu_nesne = Join-Path $nesne_klasoru "gomulu.o"
& clang @ortak -c $gomulu_dosya -o $gomulu_nesne
if ($LASTEXITCODE -ne 0) { throw "Gomulu programlar derlenemedi." }
$nesneler += $gomulu_nesne
$nesneler += $dosya_nesne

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

# Diskten gelen baytlara dokunan kod Rust'ta. Hedefin ABI'si çekirdeğinkiyle aynı (kernel kod
# modeli, red zone yok, FPU yok); core arşivinden yalnızca kullanılan kadarı bağlanır.
$rust_arsiv = Join-Path $nesne_klasoru "libfat32.a"
& rustc --edition=2021 --crate-type=staticlib --crate-name=fat32 --target=x86_64-unknown-none `
    -C opt-level=2 -C panic=abort -C force-frame-pointers=yes -C relocation-model=static `
    -D warnings -o $rust_arsiv (Join-Path $kok "kernel\rust\fat32.rs")
if ($LASTEXITCODE -ne 0) { throw "Derlenemedi: fat32.rs" }
$nesneler += $rust_arsiv

$cekirdek = Join-Path $cekirdek_klasoru "cekirdek.elf"
& ld.lld -T (Join-Path $kok "kernel\linker.ld") -nostdlib -static `
    -z max-page-size=0x1000 --no-undefined `
    -o $cekirdek @nesneler
if ($LASTEXITCODE -ne 0) { throw "Cekirdek baglanamadi." }
Write-Host "Tamam: build\esp\raiden\cekirdek.elf" -ForegroundColor Cyan
