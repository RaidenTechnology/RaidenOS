# QEMU penceresini ekrana oranlı yerleştirmek için yardımcılar; run.ps1
# nokta-kaynak olarak yükler.
#
# Ölçüler fiziksel pikselde: QEMU'nun GTK arayüzü DPI'ya duyarlı çizer
# (%125 ölçekli bir 1920x1080 ekranda 1600x900'lük misafir 1600x900 fiziksel
# piksel kaplar). Bu süreç de DPI'ya duyarlı olmazsa Windows ona 1536x864'lük
# sanal bir ekran gösterir ve hesap şaşar.

Add-Type -Namespace RaidenOS -Name Pencere -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)]
public struct RECT { public int Sol, Ust, Sag, Alt; }
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
[DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr sonra, int x, int y, int g, int y2, uint bayrak);
'@ -ErrorAction SilentlyContinue

[RaidenOS.Pencere]::SetProcessDPIAware() | Out-Null
Add-Type -AssemblyName System.Windows.Forms

# QEMU'nun GTK menü çubuğu (View, Machine...) istemci alanının içinde.
$MENU_CUBUGU = 29

# Çalışma alanına (görev çubuğu hariç), çerçeve ve menü çubuğu payıyla
# sığan, ekranın en-boy oranındaki en büyük kutu: "1600x900".
function Ekran-Kutusu {
    $e = [System.Windows.Forms.Screen]::PrimaryScreen
    $kg = $e.WorkingArea.Width - 60
    $ky = $e.WorkingArea.Height - 120
    $g = [Math]::Min($kg, [int]($ky * $e.Bounds.Width / $e.Bounds.Height))
    return "{0}x{1}" -f $g, [int]($g * $e.Bounds.Height / $e.Bounds.Width)
}

# GTK, zoom-to-fit açıkken pencereyi misafirin mod değişimlerinde büyütmez:
# pencere firmware'in ilk modunda (640x480) kalır. Penceresi belirir belirmez
# görüntü alanını kutuya getirip çalışma alanında ortalar; sonrasında
# pencere elle büyütülüp küçültülünce GTK görüntüyü oranını koruyarak ölçekler.
function Pencereyi-Yerlestir([System.Diagnostics.Process]$surec, [string]$kutu) {
    for ($i = 0; $i -lt 100 -and $surec.MainWindowHandle -eq 0; $i++) {
        Start-Sleep -Milliseconds 100
        $surec.Refresh()
    }
    $h = $surec.MainWindowHandle
    if ($h -eq 0) { Write-Warning "QEMU penceresi bulunamadi; boyutu ayarlanmadi."; return }

    $p = New-Object RaidenOS.Pencere+RECT
    $ic = New-Object RaidenOS.Pencere+RECT
    [RaidenOS.Pencere]::GetWindowRect($h, [ref]$p) | Out-Null
    [RaidenOS.Pencere]::GetClientRect($h, [ref]$ic) | Out-Null
    $cerceve_g = ($p.Sag - $p.Sol) - $ic.Sag
    $cerceve_y = ($p.Alt - $p.Ust) - $ic.Alt

    $g, $y = $kutu -split "x" | ForEach-Object { [int]$_ }
    $pg = $g + $cerceve_g
    $py = $y + $MENU_CUBUGU + $cerceve_y
    $alan = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
    $x0 = $alan.X + [Math]::Max(0, [int](($alan.Width - $pg) / 2))
    $y0 = $alan.Y + [Math]::Max(0, [int](($alan.Height - $py) / 2))
    # 0x14 = SWP_NOZORDER | SWP_NOACTIVATE
    [RaidenOS.Pencere]::SetWindowPos($h, [IntPtr]::Zero, $x0, $y0, $pg, $py, 0x14) | Out-Null
}
