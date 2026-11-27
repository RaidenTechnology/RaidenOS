# Ev sahibi tarafında FAT32: çekirdekteki Rust sürücüden bağımsız ikinci uygulama.
# Biçimleme ve dosya koyma, sürücünün yazmadığı bir diski okuyabildiğini; denetim,
# sürücünün yazdığını spec'e göre geçerli bıraktığını gösterir.
#
#   . ./tools/fat32.ps1
#   Fat32-Bicimle build\disk.img 256 2
#   Fat32-DosyaKoy build\disk.img "Ad.txt" $baytlar
#   Fat32-DizinKoy build\disk.img "" "dizin"         # kokte dizin; ikinci arguman ust dizin (kokteki)
#   Fat32-DosyaKoy build\disk.img "Ad.txt" $baytlar "dizin"
#   Fat32-Denetle build\disk.img           # bulduğu her hatayı metin olarak döndürür
#   Fat32-DosyaOku build\disk.img "/a/b"   # bayt dizisi; yoksa $null

$FAT32_SON = [uint32]0x0FFFFFF8
$FAT32_KOTU = [uint32]0x0FFFFFF7

function Fat32-Bicimle([string]$yol, [int]$mib, [int]$sek_kume) {
    $toplam = [int64]$mib * 2048
    $ayrilmis = 38                      # sürücününkinden farklı: sabit varsayılmasın
    $fat_boy = 1
    while ($true) {
        $kume = [Math]::Floor(($toplam - $ayrilmis - 2 * $fat_boy) / $sek_kume)
        $gereken = [int][Math]::Ceiling(($kume + 2) / 128)
        if ($gereken -le $fat_boy) { break }
        $fat_boy = $gereken
    }
    if ($kume -lt 65525) { throw "FAT32 icin kume sayisi yetersiz: $kume" }

    $b = New-Object byte[] 512
    [Array]::Copy([byte[]](0xEB, 0x58, 0x90), $b, 3)
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes("EVSAHIBI"), 0, $b, 3, 8)
    $b[11] = 0; $b[12] = 2; $b[13] = $sek_kume; $b[14] = $ayrilmis; $b[16] = 2; $b[21] = 0xF8
    [Array]::Copy([BitConverter]::GetBytes([uint32]$toplam), 0, $b, 32, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$fat_boy), 0, $b, 36, 4)
    $b[44] = 2; $b[48] = 1; $b[50] = 6; $b[66] = 0x29
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes("EV SAHIBI  FAT32   "), 0, $b, 71, 19)
    $b[510] = 0x55; $b[511] = 0xAA

    $f = New-Object byte[] 512
    [Array]::Copy([BitConverter]::GetBytes([uint32]0x41615252), 0, $f, 0, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]0x61417272), 0, $f, 484, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]($kume - 1)), 0, $f, 488, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]3), 0, $f, 492, 4)
    $f[510] = 0x55; $f[511] = 0xAA

    $t = New-Object byte[] 512
    [Array]::Copy([BitConverter]::GetBytes([uint32]0x0FFFFFF8), 0, $t, 0, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]0x0FFFFFFF), 0, $t, 4, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]0x0FFFFFFF), 0, $t, 8, 4)

    $s = [IO.File]::Open($yol, "Create", "ReadWrite")
    try {
        $s.SetLength($toplam * 512)
        foreach ($k in @(@(0, $b), @(6, $b), @(1, $f), @(7, $f), @($ayrilmis, $t), @(($ayrilmis + $fat_boy), $t))) {
            $s.Position = [int64]$k[0] * 512
            $s.Write($k[1], 0, 512)
        }
    } finally { $s.Close() }
}

function Fat32-TamOku($s, [byte[]]$tampon, [int]$n) {
    $o = 0
    while ($o -lt $n) {
        $r = $s.Read($tampon, $o, $n - $o)
        if ($r -le 0) { throw "disk imaji beklenenden kisa" }
        $o += $r
    }
}

# Yerinde buyutme: FAT yeni kume sayisina gore genisler, veri bolgesi sondan basa
# kaydirilir. Kume numaralari veri bolgesinin basina gore oldugundan dizin girdileri
# ve zincirler degismez. Imaj bellege okunmaz: 2 GiB ustu diskler de buyur.
function Fat32-Buyut([string]$yol, [int64]$mib) {
    $s = [IO.File]::Open($yol, "Open", "ReadWrite")
    try {
        $b = New-Object byte[] 512
        $s.Position = 0
        Fat32-TamOku $s $b 512
        if ([BitConverter]::ToUInt16($b, 11) -ne 512 -or $b[510] -ne 0x55 -or $b[511] -ne 0xAA) { throw "bolumsuz FAT32 imaji degil: $yol" }
        $ayrilmis = [int64][BitConverter]::ToUInt16($b, 14)
        $adet = [int64]$b[16]
        $sek_kume = [int64]$b[13]
        $toplam = [int64][BitConverter]::ToUInt32($b, 32)
        $fat_boy = [int64][BitConverter]::ToUInt32($b, 36)
        $fsinfo = [int64][BitConverter]::ToUInt16($b, 48)
        $yedek = [int64][BitConverter]::ToUInt16($b, 50)
        $yeni_toplam = $mib * 2048
        if ($yeni_toplam -le $toplam) { throw "disk kucultulemez: $([int64]($toplam / 2048)) MiB, istenen $mib MiB" }
        if ($yeni_toplam -gt [uint32]::MaxValue) { throw "FAT32 en cok 2 TiB olabilir" }
        $yeni_fat = $fat_boy
        while ($true) {
            $kume = [Math]::Floor(($yeni_toplam - $ayrilmis - $adet * $yeni_fat) / $sek_kume)
            $gereken = [int64][Math]::Ceiling(($kume + 2) / 128)
            if ($gereken -le $yeni_fat) { break }
            $yeni_fat = $gereken
        }
        if ($kume -gt 0x0FFFFFF5) { throw "kume sayisi FAT32 sinirini asiyor ($kume)" }

        $fat = New-Object byte[] ($yeni_fat * 512)
        $s.Position = $ayrilmis * 512
        Fat32-TamOku $s $fat ([int]($fat_boy * 512))
        $eski_veri = ($ayrilmis + $adet * $fat_boy) * 512
        $kayma = $adet * ($yeni_fat - $fat_boy) * 512
        $son = $toplam * 512
        $s.SetLength($yeni_toplam * 512)
        if ($kayma) {
            $parca = New-Object byte[] (4MB)
            while ($son -gt $eski_veri) {
                $n = [int][Math]::Min([int64]$parca.Length, $son - $eski_veri)
                $son -= $n
                $s.Position = $son
                Fat32-TamOku $s $parca $n
                $s.Position = $son + $kayma
                $s.Write($parca, 0, $n)
            }
        }
        for ($i = 0; $i -lt $adet; $i++) {
            $s.Position = ($ayrilmis + $i * $yeni_fat) * 512
            $s.Write($fat, 0, $fat.Length)
        }

        [Array]::Copy([BitConverter]::GetBytes([uint32]$yeni_toplam), 0, $b, 32, 4)
        [Array]::Copy([BitConverter]::GetBytes([uint32]$yeni_fat), 0, $b, 36, 4)
        foreach ($k in @(0, $yedek)) {
            $s.Position = $k * 512
            $s.Write($b, 0, 512)
        }
        $f = New-Object byte[] 512
        foreach ($k in @($fsinfo, ($yedek + $fsinfo))) {
            if ($fsinfo -eq 0 -or $fsinfo -ge $ayrilmis -or $k -ge $ayrilmis) { continue }
            $s.Position = $k * 512
            Fat32-TamOku $s $f 512
            if ([BitConverter]::ToUInt32($f, 0) -ne 0x41615252) { continue }
            [Array]::Copy([BitConverter]::GetBytes([uint32]::MaxValue), 0, $f, 488, 4)
            $s.Position = $k * 512
            $s.Write($f, 0, 512)
        }
        $s.Flush()
    } finally { $s.Close() }
}

function Fat32-Ac([string]$yol) {
    $d = [IO.File]::ReadAllBytes($yol)
    $bas = 0
    # Bölümsüz ya da MBR'li.
    if ([BitConverter]::ToUInt16($d, 11) -ne 512) {
        $bas = [BitConverter]::ToUInt32($d, 446 + 8) * 512
    }
    $ayrilmis = [BitConverter]::ToUInt16($d, $bas + 14)
    $adet = $d[$bas + 16]
    $fat_boy = [BitConverter]::ToUInt32($d, $bas + 36)
    $sek_kume = $d[$bas + 13]
    $toplam = [BitConverter]::ToUInt32($d, $bas + 32)
    $veri = $bas + ($ayrilmis + $adet * $fat_boy) * 512
    @{ D = $d; Fat = $bas + $ayrilmis * 512; FatBoy = $fat_boy; Adet = $adet; KumeBayt = $sek_kume * 512; Veri = $veri
       Kok = [BitConverter]::ToUInt32($d, $bas + 44); KumeSay = [Math]::Floor(($toplam - $ayrilmis - $adet * $fat_boy) / $sek_kume) }
}

function Fat32-Fat($v, [uint32]$k) { [BitConverter]::ToUInt32($v.D, $v.Fat + 4 * $k) -band 0x0FFFFFFF }
function Fat32-Lba($v, [uint32]$k) { $v.Veri + ([int64]$k - 2) * $v.KumeBayt }

# Zincir kümeleri; bozuksa $null ve neden $script:fat32_neden'de.
function Fat32-Zincir($v, [uint32]$ilk) {
    $l = New-Object 'System.Collections.Generic.List[uint32]'
    $k = $ilk
    while ($true) {
        if ($k -lt 2 -or $k -ge $v.KumeSay + 2) { $script:fat32_neden = "sinir disi kume $k"; return ,$null }
        if ($l.Count -gt $v.KumeSay) { $script:fat32_neden = "dongu"; return ,$null }
        $l.Add($k)
        $n = Fat32-Fat $v $k
        if ($n -ge $FAT32_SON) { break }
        if ($n -eq 0 -or $n -eq $FAT32_KOTU) { $script:fat32_neden = "zincir bos/kotu kumeye gidiyor: $k -> $n"; return ,$null }
        $k = $n
    }
    ,$l
}

# Bir dizinin girdileri: @{Ad; Kisa; Ilk; Boy; Dizin}. Uzun ad sağlaması burada doğrulanır.
function Fat32-Dizin($v, [uint32]$ilk, [ref]$hatalar) {
    $sonuc = @()
    $z = Fat32-Zincir $v $ilk
    if ($null -eq $z) { $hatalar.Value += "dizin zinciri: $script:fat32_neden"; return ,$sonuc }
    $parca = @{}; $sag = -1; $topl = 0
    foreach ($k in $z) {
        $o = Fat32-Lba $v $k
        for ($i = 0; $i -lt $v.KumeBayt; $i += 32) {
            $e = $o + $i
            $c = $v.D[$e]
            if ($c -eq 0) { return ,$sonuc }
            if ($c -eq 0xE5) { $parca = @{}; $topl = 0; continue }
            $nit = $v.D[$e + 11]
            if (($nit -band 0x3F) -eq 0x0F) {
                if ($c -band 0x40) { $parca = @{}; $topl = $c -band 0x3F; $sag = $v.D[$e + 13] }
                elseif ($v.D[$e + 13] -ne $sag) { $hatalar.Value += "uzun ad parcalari farkli saglama"; $topl = 0 }
                $s = New-Object char[] 13
                $yer = 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
                for ($j = 0; $j -lt 13; $j++) { $s[$j] = [BitConverter]::ToChar($v.D, $e + $yer[$j]) }
                $parca[[int]($c -band 0x3F)] = $s
                continue
            }
            if ($nit -band 0x08) { $parca = @{}; $topl = 0; continue }
            $kisa = [Text.Encoding]::ASCII.GetString($v.D, $e, 11)
            $ad = $null
            if ($topl) {
                $t = 0
                for ($j = 0; $j -lt 11; $j++) { $t = ((($t -band 1) * 128 + ($t -shr 1)) + $v.D[$e + $j]) -band 255 }
                if ($t -ne $sag -or $parca.Count -ne $topl) { $hatalar.Value += "uzun ad saglamasi tutmuyor: $kisa" }
                else {
                    $u = New-Object Text.StringBuilder
                    for ($j = 1; $j -le $topl; $j++) { foreach ($ch in $parca[$j]) { if ([int]$ch -eq 0) { break }; [void]$u.Append($ch) } }
                    $ad = $u.ToString()
                }
            }
            if (-not $ad) {
                $ad = $kisa.Substring(0, 8).TrimEnd()
                $uz = $kisa.Substring(8).TrimEnd()
                if ($uz) { $ad += ".$uz" }
            }
            $sonuc += @{ Ad = $ad; Kisa = $kisa
                         Ilk = ([uint32][BitConverter]::ToUInt16($v.D, $e + 20) * 65536) + [BitConverter]::ToUInt16($v.D, $e + 26)
                         Boy = [BitConverter]::ToUInt32($v.D, $e + 28); Dizin = [bool]($nit -band 0x10)
                         Zaman = ([uint32][BitConverter]::ToUInt16($v.D, $e + 24) * 65536) + [BitConverter]::ToUInt16($v.D, $e + 22) }
            $parca = @{}; $topl = 0
        }
    }
    ,$sonuc
}

# fsck: her hata bir satır. FAT kopyaları aynı, zincirler boyla uyumlu, küme iki kez
# sahiplenilmemiş, sahipsiz küme yok, kısa adlar dizinde benzersiz.
function Fat32-Denetle([string]$yol) {
    $v = Fat32-Ac $yol
    $hatalar = @()
    $boy = $v.FatBoy * 512
    if ($v.Adet -eq 2) {
        $a = [BitConverter]::ToString($v.D, $v.Fat, $boy); $b = [BitConverter]::ToString($v.D, $v.Fat + $boy, $boy)
        if ($a -ne $b) { $hatalar += "FAT kopyalari farkli" }
    }
    $sahip = New-Object bool[] ($v.KumeSay + 2)
    $topla = {
        param($z, $ne)
        foreach ($k in $z) {
            if ($sahip[$k]) { $script:h += "kume iki kez sahiplenilmis: $k ($ne)" }
            $sahip[$k] = $true
        }
    }
    $script:h = @()
    $kz = Fat32-Zincir $v $v.Kok
    if ($null -eq $kz) { return @("kok zinciri: $script:fat32_neden") }
    & $topla $kz "kok"
    $yigin = New-Object System.Collections.Stack
    $yigin.Push(@{ Ilk = $v.Kok; Yol = "" })
    while ($yigin.Count) {
        $d = $yigin.Pop()
        $kisalar = @{}
        foreach ($e in (Fat32-Dizin $v $d.Ilk ([ref]$hatalar))) {
            if ($e.Kisa -eq ".          " -or $e.Kisa -eq "..         ") { continue }
            $tam = "$($d.Yol)/$($e.Ad)"
            if ($kisalar.ContainsKey($e.Kisa)) { $hatalar += "ayni kisa ad: $($e.Kisa)" }
            $kisalar[$e.Kisa] = 1
            if ($e.Dizin) {
                $z = Fat32-Zincir $v $e.Ilk
                if ($null -eq $z) { $hatalar += "$tam : $script:fat32_neden"; continue }
                & $topla $z $tam
                $yigin.Push(@{ Ilk = $e.Ilk; Yol = $tam })
            } elseif ($e.Boy -eq 0) {
                if ($e.Ilk -ne 0) { $hatalar += "$tam : bos dosyanin kumesi var" }
            } else {
                $z = Fat32-Zincir $v $e.Ilk
                if ($null -eq $z) { $hatalar += "$tam : $script:fat32_neden"; continue }
                & $topla $z $tam
                $gereken = [Math]::Ceiling($e.Boy / $v.KumeBayt)
                if ($z.Count -ne $gereken) { $hatalar += "$tam : boy $($e.Boy) icin $gereken kume gerekir, zincir $($z.Count)" }
            }
        }
    }
    for ($k = 2; $k -lt $v.KumeSay + 2; $k++) {
        $d = Fat32-Fat $v $k
        if ($d -ne 0 -and $d -ne $FAT32_KOTU -and -not $sahip[$k]) { $hatalar += "sahipsiz kume: $k" }
    }
    @($hatalar) + @($script:h)
}

function Fat32-DosyaOku([string]$yol, [string]$dosya) {
    $v = Fat32-Ac $yol
    $h = @()
    $ilk = $v.Kok
    $e = $null
    foreach ($p in ($dosya.Trim("/") -split "/")) {
        $e = (Fat32-Dizin $v $ilk ([ref]$h)) | Where-Object { $_.Ad -ceq $p } | Select-Object -First 1
        if (-not $e) { return $null }
        $ilk = $e.Ilk
    }
    if ($e.Dizin) { return $null }
    $c = New-Object byte[] $e.Boy
    if (-not $e.Boy) { return ,$c }
    $z = Fat32-Zincir $v $e.Ilk
    if ($null -eq $z) { return $null }
    $k = 0
    foreach ($kume in $z) {
        $n = [Math]::Min($v.KumeBayt, $e.Boy - $k)
        [Array]::Copy($v.D, (Fat32-Lba $v $kume), $c, $k, $n)
        $k += $n
    }
    ,$c
}

function Fat32-DosyaDegistir([string]$yol, [string]$dosya, [byte[]]$veri) {
    $v = Fat32-Ac $yol
    $h = @()
    $e = (Fat32-Dizin $v $v.Kok ([ref]$h)) | Where-Object { $_.Ad -ceq $dosya } | Select-Object -First 1
    if (-not $e -or $e.Boy -ne $veri.Length) { throw "ayni boyda dosya yok: $dosya" }
    $k = 0
    foreach ($kume in (Fat32-Zincir $v $e.Ilk)) {
        $n = [Math]::Min($v.KumeBayt, $e.Boy - $k)
        [Array]::Copy($veri, $k, $v.D, (Fat32-Lba $v $kume), $n)
        $k += $n
    }
    [IO.File]::WriteAllBytes($yol, $v.D)
}

function Denetim-Denetle([string]$yol) {
    $b = Fat32-DosyaOku $yol "denetim.kayit"
    if ($null -eq $b) { return @("denetim.kayit yok") }
    $sha = [Security.Cryptography.SHA256]::Create()
    $u = New-Object Text.UTF8Encoding($false)
    $sifir = "0" * 64
    $onceki = $sifir
    $son = 0
    $n = 0
    $h = @()
    foreach ($s in $u.GetString($b).Split("`n")) {
        $n++
        if (-not $s) { continue }
        $a = $s.Split("|")
        if ($a.Count -ne 14 -or $a[0] -cne "R1" -or $a[13].Length -ne 64) { $h += "satir ${n}: bicim"; continue }
        if ($a[3] -ceq "zincir-kopuk") { $onceki = $sifir; $son = 0 }
        $g = $a[0..12] -join "|"
        $o = ($sha.ComputeHash($u.GetBytes("$onceki|$g")) | ForEach-Object { $_.ToString("x2") }) -join ""
        if ($o -cne $a[13]) { $h += "satir ${n}: ozet" }
        if ([int64]$a[1] -ne $son + 1) { $h += "satir ${n}: sira" }
        $son = [int64]$a[1]
        $onceki = $a[13]
    }
    $h
}

# Köke uzun adla dosya koyar (bitişik kümeler). Yalnızca biçimlenmiş yeni imaj içindir.
function Fat32-UstKume($v, [string]$ust) {
    if (-not $ust) { return $v.Kok }
    $h = @()
    $e = (Fat32-Dizin $v $v.Kok ([ref]$h)) | Where-Object { $_.Ad -ceq $ust -and $_.Dizin } | Select-Object -First 1
    if (-not $e) { throw "ust dizin yok: $ust" }
    $e.Ilk
}

function Fat32-DizinKoy([string]$yol, [string]$ust, [string]$ad) {
    $v = Fat32-Ac $yol
    $uk = Fat32-UstKume $v $ust
    $ilk = 3
    while ((Fat32-Fat $v $ilk) -ne 0) { $ilk++ }
    foreach ($n in 0..($v.Adet - 1)) {
        [Array]::Copy([BitConverter]::GetBytes([uint32]0x0FFFFFFF), 0, $v.D, $v.Fat + $n * $v.FatBoy * 512 + 4 * $ilk, 4)
    }
    $b = Fat32-Lba $v $ilk
    [Array]::Clear($v.D, $b, $v.KumeBayt)
    foreach ($nokta in @(@(".", $ilk), @("..", $(if ($ust) { $uk } else { 0 })))) {
        $e = New-Object byte[] 32
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes($nokta[0].PadRight(11)), $e, 11)
        $e[11] = 0x10
        [Array]::Copy([BitConverter]::GetBytes([uint16]($nokta[1] -shr 16)), 0, $e, 20, 2)
        [Array]::Copy([BitConverter]::GetBytes([uint16]($nokta[1] -band 0xFFFF)), 0, $e, 26, 2)
        [Array]::Copy($e, 0, $v.D, $b, 32)
        $b += 32
    }
    Fat32-GirdiYaz $v $uk $ad ("K{0:D7}   " -f $ilk) $ilk 0 0x10
    [IO.File]::WriteAllBytes($yol, $v.D)
}

function Fat32-GirdiYaz($v, [uint32]$dizin, [string]$ad, [string]$kisa_ad, [uint32]$ilk, [uint32]$boy, [byte]$nit, [uint32]$zaman = 0, [uint32]$olusma = 0) {
    $o = Fat32-Lba $v $dizin
    $son = $o + $v.KumeBayt
    while ($o -lt $son -and $v.D[$o] -ne 0) { $o += 32 }
    $kisa = [Text.Encoding]::ASCII.GetBytes($kisa_ad)
    $t = 0
    foreach ($c in $kisa) { $t = ((($t -band 1) * 128 + ($t -shr 1)) + $c) -band 255 }
    $birim = $ad.ToCharArray()
    $parca = [int][Math]::Ceiling($birim.Length / 13)
    # Dizin tek kumedir; tasan girdi sonraki kumeyi ezerdi.
    if ($o + 32 * ($parca + 1) -gt $son) { throw "dizin kumesi dolu: $ad" }
    $yer = 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
    for ($p = $parca; $p -ge 1; $p--) {
        $e = New-Object byte[] 32
        $e[0] = $p
        if ($p -eq $parca) { $e[0] = $p -bor 0x40 }
        $e[11] = 0x0F; $e[13] = $t
        for ($j = 0; $j -lt 13; $j++) {
            $q = ($p - 1) * 13 + $j
            $u = if ($q -lt $birim.Length) { [uint16]$birim[$q] } elseif ($q -eq $birim.Length) { [uint16]0 } else { [uint16]0xFFFF }
            [Array]::Copy([BitConverter]::GetBytes($u), 0, $e, $yer[$j], 2)
        }
        [Array]::Copy($e, 0, $v.D, $o, 32)
        $o += 32
    }
    $e = New-Object byte[] 32
    [Array]::Copy($kisa, $e, 11)
    $e[11] = $nit
    [Array]::Copy([BitConverter]::GetBytes([uint16]($ilk -shr 16)), 0, $e, 20, 2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]($ilk -band 0xFFFF)), 0, $e, 26, 2)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$boy), 0, $e, 28, 4)
    # FAT zamani (tarih << 16 | saat): yazma ve erisim alanlarina; olusma verilmezse o da ayni deger.
    if (-not $olusma) { $olusma = $zaman }
    [Array]::Copy([BitConverter]::GetBytes([uint16]($olusma -band 0xFFFF)), 0, $e, 14, 2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]($olusma -shr 16)), 0, $e, 16, 2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]($zaman -band 0xFFFF)), 0, $e, 22, 2)
    foreach ($y in 18, 24) { [Array]::Copy([BitConverter]::GetBytes([uint16]($zaman -shr 16)), 0, $e, $y, 2) }
    [Array]::Copy($e, 0, $v.D, $o, 32)
}

# Fat32-Zaman 2019 3 4 5 6 8 -> FAT paketli zaman (saniye 2'lik).
function Fat32-Zaman([int]$yil, [int]$ay, [int]$gun, [int]$saat = 0, [int]$dakika = 0, [int]$saniye = 0) {
    [uint32]((($yil - 1980) -shl 25) -bor ($ay -shl 21) -bor ($gun -shl 16) -bor ($saat -shl 11) -bor ($dakika -shl 5) -bor [Math]::Floor($saniye / 2))
}

function Fat32-DosyaKoy([string]$yol, [string]$ad, [byte[]]$veri, [string]$ust = "", [uint32]$zaman = 0, [uint32]$olusma = 0) {
    $v = Fat32-Ac $yol
    $uk = Fat32-UstKume $v $ust
    $gerek = [Math]::Max(1, [Math]::Ceiling($veri.Length / $v.KumeBayt))
    $ilk = 3
    while ((Fat32-Fat $v $ilk) -ne 0) { $ilk++ }
    for ($i = 0; $i -lt $gerek; $i++) {
        $sonraki = if ($i -eq $gerek - 1) { [uint32]0x0FFFFFFF } else { [uint32]($ilk + $i + 1) }
        foreach ($n in 0..($v.Adet - 1)) {
            [Array]::Copy([BitConverter]::GetBytes($sonraki), 0, $v.D, $v.Fat + $n * $v.FatBoy * 512 + 4 * ($ilk + $i), 4)
        }
    }
    [Array]::Copy($veri, 0, $v.D, (Fat32-Lba $v $ilk), $veri.Length)
    Fat32-GirdiYaz $v $uk $ad ("K{0:D7}   " -f $ilk) $ilk $veri.Length 0x20 $zaman $olusma
    [IO.File]::WriteAllBytes($yol, $v.D)
}
