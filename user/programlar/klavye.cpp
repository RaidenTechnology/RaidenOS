#include "../rt/raiden.hpp"

using namespace raiden;

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: klavye\n");
        return 2;
    }
    AygitDurumu d;
    if (aygit_oku(AYGIT_KLAVYE, &d) < 0) {
        yaz("klavye: okunamadi\n");
        return 1;
    }
    if (!d.var) {
        yaz("klavye: yok\n");
        return 0;
    }
    const auto acik = [](bool v) { return v ? "acik" : "kapali"; };
    Metin m;
    m.ek("klavye: Num Lock ").ek(acik(d.num)).ek(", Caps Lock ").ek(acik(d.caps)).ek(", Scroll Lock ").ek(acik(d.kaydirma)).ek("; LED ");
    if (d.led_onay == 0xFF) m.ek("onaylanmadi");
    else {
        const char* adlar[] = {"scroll", "num", "caps"};
        bool ilk = true;
        for (int i = 0; i < 3; i++)
            if (d.led_onay >> i & 1) {
                m.ek(ilk ? "" : "+").ek(adlar[i]);
                ilk = false;
            }
        m.ek(ilk ? "sonuk" : "").ek(d.led_onay == d.led_maske ? " onayli" : " eski");
    }
    m.ek("; olu tus ");
    if (d.olu) m.utf8(d.olu);
    else m.ek("yok");
    m.ek("; kayip ").sayi(d.kayip).ek("\n").bas();
    return 0;
}
