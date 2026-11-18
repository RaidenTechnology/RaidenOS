# AirBlade Android yardimci uygulamasini Gradle olmadan derler:
#   ./tools/android-derle.ps1            # build\android\airblade-yardimci.apk
# Gerekenler: Android SDK (platforms;android-35, build-tools;35.0.0) ve JDK 17.
# Once Android'den bagimsiz protokol siniflari masaustu JDK ile derlenip birim sinamasi kosar.
# Imza anahtari build\android\hata-ayiklama.jks'dir; yoksa keytool ile uretilir, depoya girmez.

param([string]$Sdk = $(if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { Join-Path $env:LOCALAPPDATA "Android\Sdk" }))

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot
$kaynak = Join-Path $kok "android\airblade-yardimci"
$hedef = Join-Path $kok "build\android"
$is = Join-Path $hedef "is"
$araclar = Join-Path $Sdk "build-tools\35.0.0"
$jar = Join-Path $Sdk "platforms\android-35\android.jar"
foreach ($y in @($araclar, $jar)) { if (-not (Test-Path $y)) { throw "Android SDK parcasi yok: $y" } }

# Araclar uyarilarini stderr'e yazar; PowerShell 5.1 bunlari Stop altinda hata sayar, cikis kodu esas alinir.
function Kos([string]$ad, [string[]]$arg) {
    $eski = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $ad @arg 2>&1 | ForEach-Object { "$_" }
    $k = $LASTEXITCODE
    $ErrorActionPreference = $eski
    if ($k -ne 0) { throw "$(Split-Path $ad -Leaf) basarisiz ($k)" }
}

Remove-Item $is -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $is, "$is\gen", "$is\sinif", "$is\dex", "$is\birim" | Out-Null
$saf = @("Protokol.java", "Baglanti.java", "Yoklayici.java") | ForEach-Object { Join-Path $kaynak "src\os\raiden\airblade\$_" }

# Birim sinamasi: Android kutuphanesi gerekmeyen siniflar.
Kos "javac" (@("-encoding", "UTF-8", "-Xlint:all", "-Werror", "-d", "$is\birim") + $saf + @((Join-Path $kaynak "sinama\os\raiden\airblade\Sinama.java")))
Kos "java" @("-cp", "$is\birim", "os.raiden.airblade.Sinama", "birim")

Kos (Join-Path $araclar "aapt2.exe") @("compile", "--dir", (Join-Path $kaynak "res"), "-o", "$is\kaynak.zip")
Kos (Join-Path $araclar "aapt2.exe") @("link", "-o", "$is\ham.apk", "-I", $jar, "--manifest", (Join-Path $kaynak "AndroidManifest.xml"),
    "--java", "$is\gen", "--min-sdk-version", "29", "--target-sdk-version", "35", "$is\kaynak.zip")
$java = @(Get-ChildItem (Join-Path $kaynak "src") -Recurse -Filter *.java | ForEach-Object FullName) + @(Get-ChildItem "$is\gen" -Recurse -Filter *.java | ForEach-Object FullName)
# -source 8: bootclasspath ancak 8 ile kullanilabilir; boylece yalnizca android.jar API'leri derlenir.
# android.jar'da LambdaMetafactory yok; lambdalar icin build-tools'taki core-lambda-stubs.jar, d8 sonra donusturur.
Kos "javac" (@("-encoding", "UTF-8", "-source", "8", "-target", "8", "-Xlint:-options", "-Xlint:unchecked", "-bootclasspath", $jar,
    "-classpath", (Join-Path $araclar "core-lambda-stubs.jar"), "-d", "$is\sinif") + $java)
$siniflar = @(Get-ChildItem "$is\sinif" -Recurse -Filter *.class | ForEach-Object FullName)
Kos (Join-Path $araclar "d8.bat") (@("--release", "--min-api", "29", "--lib", $jar, "--output", "$is\dex") + $siniflar)

Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$z = [IO.Compression.ZipFile]::Open("$is\ham.apk", "Update")
try { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, "$is\dex\classes.dex", "classes.dex") } finally { $z.Dispose() }
Kos (Join-Path $araclar "zipalign.exe") @("-P", "16", "-f", "4", "$is\ham.apk", "$is\hizali.apk")

$ks = Join-Path $hedef "hata-ayiklama.jks"
if (-not (Test-Path $ks)) {
    Kos "keytool" @("-genkeypair", "-keystore", $ks, "-storepass", "android", "-keypass", "android", "-alias", "airblade", "-keyalg", "EC", "-groupname", "secp256r1",
        "-sigalg", "SHA256withECDSA", "-validity", "3650", "-dname", "CN=AirBlade Hata Ayiklama")
}
$apk = Join-Path $hedef "airblade-yardimci.apk"
Kos (Join-Path $araclar "apksigner.bat") @("sign", "--ks", $ks, "--ks-pass", "pass:android", "--ks-key-alias", "airblade", "--out", $apk, "$is\hizali.apk")
Kos (Join-Path $araclar "apksigner.bat") @("verify", $apk)
"Tamam: $apk ($([Math]::Round((Get-Item $apk).Length / 1024)) KB)"
