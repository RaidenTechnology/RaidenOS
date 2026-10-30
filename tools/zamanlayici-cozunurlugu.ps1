# Windows 11, görünmeyen ya da ön planda olmayan bir sürecin
# timeBeginPeriod(1) isteğini birkaç saniye sonra yok sayar (güç kısıtlama).
# QEMU'nun zamanlayıcıları o zaman 15,6 ms'lik varsayılan çözünürlüğe düşer:
# misafirdeki 1000 Hz tik boştayken ~65 Hz'e iner. Bu betik, verilen süreci
# o kısıtlamadan çıkarır; QEMU'yu başlatan betikler nokta-kaynak olarak yükler.

Add-Type -Namespace RaidenOS -Name GucKisitlama -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)]
public struct PROCESS_POWER_THROTTLING_STATE {
    public uint Version;
    public uint ControlMask;
    public uint StateMask;
}
[DllImport("kernel32.dll", SetLastError = true)]
public static extern bool SetProcessInformation(IntPtr hProcess, int ProcessInformationClass,
    ref PROCESS_POWER_THROTTLING_STATE ProcessInformation, uint ProcessInformationSize);
'@ -ErrorAction SilentlyContinue

function Zamanlayiciyi-Kisma([System.Diagnostics.Process]$surec) {
    $durum = New-Object RaidenOS.GucKisitlama+PROCESS_POWER_THROTTLING_STATE
    $durum.Version = 1                       # PROCESS_POWER_THROTTLING_CURRENT_VERSION
    $durum.ControlMask = 0x1 -bor 0x4        # EXECUTION_SPEED | IGNORE_TIMER_RESOLUTION
    $durum.StateMask = 0                     # ikisi de KAPALI: kısma
    $boyut = [Runtime.InteropServices.Marshal]::SizeOf($durum)
    # 4 = ProcessPowerThrottling
    if (-not [RaidenOS.GucKisitlama]::SetProcessInformation($surec.Handle, 4, [ref]$durum, $boyut)) {
        Write-Warning "QEMU guc kisitlamasindan cikarilamadi (hata $([Runtime.InteropServices.Marshal]::GetLastWin32Error())); tikler bosta ~65 Hz'e dusebilir."
    }
}
