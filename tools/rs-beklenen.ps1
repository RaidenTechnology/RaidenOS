# user/rs/beklenen/*.txt: her betiğin çıktısı, aynı kaynağın yerli derlemesinden (g++ ve
# gerçek libstdc++). Sınanan yorumlayıcı değil kütüphane ve çekirdek: yorumlayıcı aynı,
# fark varsa altındakilerdedir. std çıkışı önce, hata çıkışı sonra; NO_COLOR açık.
#
#   ./tools/rs-beklenen.ps1

$ErrorActionPreference = "Stop"
$kok = Split-Path $PSScriptRoot
$env:Path = "$env:USERPROFILE\tools\w64devkit\bin;$env:Path"
$cikti = Join-Path $kok "build\rs-yerli"
New-Item -ItemType Directory -Force $cikti | Out-Null
$exe = Join-Path $cikti "rs.exe"
$main = Join-Path $kok "user\rs\yerli_main.cpp"
$kaynaklar = @(Get-ChildItem (Join-Path $kok "user\rs\src") -Filter *.cpp | ForEach-Object FullName) + @($main)
& g++ -std=c++20 -O1 -DYERLI_SINAMA "-I$(Join-Path $kok 'user\rs')" @kaynaklar -o $exe
if ($LASTEXITCODE -ne 0) { throw "Yerli derleme basarisiz" }

$env:NO_COLOR = "1"
$utf8 = New-Object Text.UTF8Encoding($false)
foreach ($klasor in "examples", "testler") {
    Push-Location (Join-Path $kok "user\rs\$klasor")
    try {
        foreach ($d in Get-ChildItem -Filter *.rai) {
            $bilgi = New-Object Diagnostics.ProcessStartInfo
            $bilgi.FileName = $exe
            $bilgi.Arguments = $d.Name
            $bilgi.WorkingDirectory = $d.DirectoryName
            $bilgi.UseShellExecute = $false
            $bilgi.RedirectStandardOutput = $true
            $bilgi.RedirectStandardError = $true
            $bilgi.RedirectStandardInput = $true
            $bilgi.StandardOutputEncoding = $utf8
            $bilgi.StandardErrorEncoding = $utf8
            $s = [Diagnostics.Process]::Start($bilgi)
            $s.StandardInput.Close()
            $h = $s.StandardError.ReadToEndAsync()
            $o = $s.StandardOutput.ReadToEnd()
            $s.WaitForExit()
            $hedef = Join-Path $kok "user\rs\beklenen\$($d.BaseName).txt"
            [IO.File]::WriteAllText($hedef, ($o + $h.Result).Replace("`r", ""), $utf8)
            Write-Host ("{0,-28} cikis {1}, {2} bayt" -f $d.Name, $s.ExitCode, ($o.Length + $h.Result.Length))
        }
    } finally {
        Pop-Location
    }
}
