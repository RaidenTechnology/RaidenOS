"""kernel/surucu/klavye.cpp icindeki TR_Q tablosunu ve olu tus bilesimlerini
Windows'un Turkce Q duzeniyle (KBDTUQ.DLL) karsilastirir.

DLL yalnizca okunur: KbdLayerDescriptor'in dondurdugu KBDTABLES yapisi
gezilir, klavye duzeni yuklenmez ve sistem ayari degismez.

    python tools/klavye-denetle.py

Fark yoksa 0, varsa 1 ile cikar.
"""
import ctypes
import pathlib
import re
import sys

KOK = pathlib.Path(__file__).resolve().parent.parent
KAYNAK = KOK / "kernel" / "surucu" / "klavye.cpp"
DLL = r"C:\Windows\System32\KBDTUQ.DLL"

WCH_NONE, WCH_DEAD = 0xF000, 0xF001
CAPLOK, CAPLOKALTGR = 0x01, 0x04
KBDNUMPAD = 0x800
# Num Lock acikken tus takimi tarama kodlarinin VK karsiliklari.
TUS_TAKIMI = {0x47: 0x67, 0x48: 0x68, 0x49: 0x69, 0x4B: 0x64, 0x4C: 0x65, 0x4D: 0x66,
              0x4F: 0x61, 0x50: 0x62, 0x51: 0x63, 0x52: 0x60, 0x53: 0x6E}
SUTUNLAR = ("normal", "shift", "altgr", "shift_altgr")
DEGISTIRICI = {"normal": 0, "shift": 1, "altgr": 6, "shift_altgr": 7}
# Bilerek farkli birakilanlar: Enter satir sonu olarak '\n' uretir (Windows '\r');
# Windows'ta Shift tus takiminda Num Lock'u gecici kapatir, RaidenOS rakam yazar.
ISTISNA = {(0x1C, "normal"), (0x1C, "shift")} | {(k, "shift") for k in TUS_TAKIMI}

KACIS = {"\\\\": "\\", "\\'": "'", '\\"': '"', "\\b": "\b", "\\t": "\t", "\\n": "\n"}
DEGER = re.compile(r"0x[0-9A-Fa-f]+|u?'(?:\\.|[^'])'")


def deger(s):
    if s.startswith("0x"):
        return int(s, 16)
    ic = s[s.index("'") + 1:-1]
    return ord(KACIS.get(ic, ic))


def kaynak_oku():
    metin = KAYNAK.read_text(encoding="utf-8")
    govde = metin[metin.index("constexpr Tablo TR_Q"):]
    govde = govde[:govde.index("return t;")]
    tablo = {}
    for m in re.finditer(r"\bk\((0x[0-9A-Fa-f]+),((?:\s*(?:" + DEGER.pattern + r"),?)+)\s*\);", govde):
        degerler = [deger(d) for d in DEGER.findall(m.group(2))]
        assert 2 <= len(degerler) <= 4, m.group(0)
        tablo[int(m.group(1), 16)] = dict(zip(SUTUNLAR, degerler + [0] * (4 - len(degerler))))
    harf = metin[metin.index("constexpr bool harf_mi"):]
    harf = harf[:harf.index("}")]
    harfler = set("abcdefghijklmnopqrstuvwxyz") | {chr(deger(d)) for d in DEGER.findall(harf)[2:]}
    assert "'a' && c <= 'z'" in harf, "harf_mi bicimi degisti"
    bilesim = {}
    for m in re.finditer(r"\{u'(.)', u\"([^\"]+)\", u\"([^\"]+)\"\}", metin):
        assert len(m.group(2)) == len(m.group(3)), m.group(0)
        for t, s in zip(m.group(2), m.group(3)):
            bilesim[(m.group(1), t)] = s
    return tablo, harfler, bilesim


def dll_oku():
    k = ctypes.WinDLL(DLL)
    k.KbdLayerDescriptor.restype = ctypes.c_void_p
    p = k.KbdLayerDescriptor()
    P = ctypes.sizeof(ctypes.c_void_p)
    ptr = lambda a: ctypes.c_void_p.from_address(a).value
    u8 = lambda a: ctypes.c_uint8.from_address(a).value
    u16 = lambda a: ctypes.c_uint16.from_address(a).value
    u32 = lambda a: ctypes.c_uint32.from_address(a).value

    degistiriciler = ptr(p)
    azami = u16(degistiriciler + P)
    sutun_no = [u8(degistiriciler + P + 2 + i) for i in range(azami + 1)]
    vk_tablo = {}
    t = ptr(p + P)
    while ptr(t):
        e, n, boy = ptr(t), u8(t + P), u8(t + P + 1)
        while u8(e):
            vk, oz = u8(e), u8(e + 1)
            w = [u16(e + 2 + 2 * j) for j in range(n)]
            if vk != 0xFF:
                vk_tablo[vk] = (oz, w, [False] * n)
                son = vk
            else:
                oz0, w0, olu0 = vk_tablo[son]
                for j, c in enumerate(w):
                    if w0[j] == WCH_DEAD:
                        w0[j], olu0[j] = c, True
            e += boy
        t += 2 * P
    olu = {}
    d = ptr(p + 2 * P)
    while u32(d):
        b = u32(d)
        olu[(chr(b >> 16), chr(b & 0xFFFF))] = chr(u16(d + 4))
        d += 8
    vsc = ptr(p + 6 * P)
    vsc_sayi = u8(p + 7 * P)
    tarama = [u16(vsc + 2 * i) for i in range(vsc_sayi)]
    return sutun_no, vk_tablo, olu, tarama


def adi(c):
    return "yok" if not c else (f"'{chr(c)}'" if 0x20 < c < 0x7F else f"U+{c:04X}")


def main():
    tablo, harfler, bilesim = kaynak_oku()
    sutun_no, vk_tablo, olu, tarama = dll_oku()
    olu_karakter = {o for o, _ in bilesim}
    farklar = []
    hucre = 0
    for kod in range(0x01, 0x59):
        bizim = tablo.get(kod, dict.fromkeys(SUTUNLAR, 0))
        vk = tarama[kod]
        vk = TUS_TAKIMI[kod] if vk & KBDNUMPAD else vk & 0xFF
        oz, w, olu_mu = vk_tablo.get(vk, (0, [], []))
        for s in SUTUNLAR:
            j = sutun_no[DEGISTIRICI[s]]
            win = w[j] if j < len(w) and w[j] != WCH_NONE else 0
            win_olu = j < len(olu_mu) and olu_mu[j]
            if (kod, s) in ISTISNA:
                continue
            hucre += 1
            if bizim[s] != win:
                farklar.append(f"0x{kod:02X} {s}: RaidenOS {adi(bizim[s])}, KBDTUQ {adi(win)}")
            elif win and (chr(win) in olu_karakter) != win_olu:
                farklar.append(f"0x{kod:02X} {s}: {adi(win)} olu tus olmali: {win_olu}")
        if w:
            caps = bool(bizim["normal"]) and chr(bizim["normal"]) in harfler
            if caps != bool(oz & CAPLOK):
                farklar.append(f"0x{kod:02X}: Caps Lock RaidenOS {caps}, KBDTUQ {bool(oz & CAPLOK)}")
            caps_altgr = bool(bizim["shift_altgr"])
            if caps_altgr != bool(oz & CAPLOKALTGR):
                farklar.append(f"0x{kod:02X}: AltGr'de Caps Lock RaidenOS {caps_altgr}, KBDTUQ {bool(oz & CAPLOKALTGR)}")
    win_olu_tus = {o for o, _ in olu}
    if win_olu_tus != olu_karakter:
        farklar.append("olu tuslar: RaidenOS " + " ".join(adi(ord(c)) for c in sorted(olu_karakter)) +
                       ", KBDTUQ " + " ".join(adi(ord(c)) for c in sorted(win_olu_tus)))
    for (o, t), s in sorted(olu.items()):
        if t == " ":
            continue
        if bilesim.get((o, t)) != s:
            bizim = bilesim.get((o, t))
            farklar.append(f"bilesim {adi(ord(o))} + {adi(ord(t))}: RaidenOS {adi(ord(bizim) if bizim else 0)}, KBDTUQ {adi(ord(s))}")
    ek = sorted(s for (o, t), s in bilesim.items() if (o, t) not in olu)

    for f in farklar:
        print("FARK", f)
    ozet = (f"klavye-denetle: {hucre} hucre, {len(olu_karakter)} olu tus, "
            f"{sum(1 for (o, t) in olu if t != ' ')} bilesim KBDTUQ ile karsilastirildi")
    if ek:
        ozet += "; RaidenOS'ta fazladan bilesim: " + " ".join(f"U+{ord(c):04X}" for c in ek)
    print(ozet + (f"; {len(farklar)} fark" if farklar else "; fark yok"))
    return 1 if farklar else 0


if __name__ == "__main__":
    sys.exit(main())
