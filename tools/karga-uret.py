#!/usr/bin/env python3
"""Gösterideki kargayı üretir: arkadan görünen, başını sola çevirmiş, dalda
tünemiş bir karga. Çıktı bir ASCII maske; çekirdek her hücreyi bir '0' ya da
'1' hanesi olarak, karakterine göre renkle çizer.

    python tools/karga-uret.py            # kernel/gosteri/karga.inc
    python tools/karga-uret.py --onizle   # + build/karga*-onizleme.png

Şekiller piksel uzayında tanımlanır (hücre 8x12; kare bir hücrede daire
yumurtaya dönerdi), her hücrenin merkezi örneklenir. Maske karakterleri:

    .  boş        #  tüy        %  tüy kenarı     @  parlaklık (ışık solda)
    *  gölge      B  gaga       ^  gaga sırtı     E  göz (alev kaynağı)
    =  dal

Üretilen .inc elle de düzenlenebilir; betik yeniden çalışırsa ezilir.
"""
import math
import sys
from pathlib import Path

HUCRE_G, HUCRE_Y = 8, 12
# Şekiller 800x624 piksellik bir tasarım uzayında; OLCEK onu ekrandaki
# boyuta indirir (alev, karganın üstünde çubuklara varmadan sönsün diye).
OLCEK = 0.78
SUTUN, SATIR = round(100 * OLCEK), round(52 * OLCEK)
PG, PY = SUTUN * HUCRE_G, SATIR * HUCRE_Y


def merkez(c, r):
    """Hücre merkezinin tasarım uzayındaki karşılığı."""
    return ((c * HUCRE_G + HUCRE_G / 2) / OLCEK, (r * HUCRE_Y + HUCRE_Y / 2) / OLCEK)

KOK = Path(__file__).resolve().parent.parent


# ---- Şekiller ---------------------------------------------------------------

def elips(x, y, cx, cy, rx, ry, aci=0.0):
    a = math.radians(aci)
    dx, dy = x - cx, y - cy
    u = dx * math.cos(a) + dy * math.sin(a)
    v = -dx * math.sin(a) + dy * math.cos(a)
    return (u / rx) ** 2 + (v / ry) ** 2 <= 1.0


def cokgen(x, y, noktalar):
    ic = False
    j = len(noktalar) - 1
    for i, (xi, yi) in enumerate(noktalar):
        xj, yj = noktalar[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            ic = not ic
        j = i
    return ic


def serit(x, y, a, b, kalinlik):
    """a'dan b'ye kalın çizgi."""
    (ax, ay), (bx, by) = a, b
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
    px, py = ax + t * dx, ay + t * dy
    return math.hypot(x - px, y - py) <= kalinlik / 2


# Kanatlar katlı; arkadan bakınca geniş omuzlar, ortada bir oluk ve
# kuyruğun üstünde çaprazlanan uzun uçuş tüyleri. Sağ kanat solun aynası.
SOL_KANAT = [(432, 186), (380, 168), (318, 172), (276, 190), (252, 224),
             (246, 262), (254, 320), (272, 390), (298, 458), (328, 522),
             (360, 576), (392, 618), (408, 634), (422, 612), (428, 540),
             (432, 400)]
SAG_KANAT = [(860 - x, y) for x, y in SOL_KANAT]
KUYRUK = [(392, 500), (468, 500), (500, 592), (470, 616), (430, 628),
          (390, 616), (360, 592)]
GAGA = [(356, 48), (318, 54), (280, 64), (244, 80), (212, 100), (186, 124),
        (176, 142), (190, 140), (216, 132), (252, 128), (296, 130), (352, 140)]
AGIZ = ((344, 112), (196, 134))
# Kuzgunun kabarık boğaz tüyleri: sola taşan sivri tutamlar.
GERDAN = [(356, 128), (326, 146), (310, 138), (316, 162), (292, 170),
          (312, 186), (288, 198), (314, 206), (300, 222), (330, 222),
          (322, 240), (360, 232), (390, 196)]
GOZ = (382, 76)
# Baş sağa dönünce baş, gaga, gerdan ve göz bu eksende aynalanır; gövde
# (kanatlar onun etrafında simetrik) yerinde kalır.
EKSEN = 430


def bas_x(x, sag):
    return 2 * EKSEN - x if sag else x


def bolge(x, y, sag=False):
    """Bu pikselde ne var? Öndekinden arkadakine doğru sorulur."""
    bx = bas_x(x, sag)
    if math.hypot(bx - GOZ[0], y - GOZ[1]) <= 9:
        return "goz"
    if cokgen(bx, y, GAGA):
        return "gaga"
    if elips(bx, y, 404, 86, 76, 66):
        return "bas"
    if cokgen(bx, y, GERDAN):
        return "gerdan"
    if elips(x, y, 424, 160, 80, 66):
        return "boyun"
    if cokgen(x, y, SOL_KANAT):
        return "sol_kanat"
    if cokgen(x, y, SAG_KANAT):
        return "sag_kanat"
    if cokgen(x, y, KUYRUK):
        return "kuyruk"
    if serit(x, y, (0, 540), (800, 566), 28):
        return "dal"
    return None


# ---- Gölgelendirme ----------------------------------------------------------

def maske_uret(sag=False):
    b = [[bolge(*merkez(c, r), sag) for c in range(SUTUN)] for r in range(SATIR)]
    karga = lambda c, r: 0 <= c < SUTUN and 0 <= r < SATIR and b[r][c] not in (None, "dal")

    satirlar = []
    for r in range(SATIR):
        s = []
        for c in range(SUTUN):
            x, y = merkez(c, r)
            k = b[r][c]
            if k in ("goz", "gaga", "bas", "gerdan"):
                x = bas_x(x, sag)               # dokular başın kendi uzayında
            if k is None:
                s.append(".")
            elif k == "dal":
                s.append("=" if (c * 7 + r * 3) % 11 else "*")   # kabuk çatlakları
            elif k == "goz":
                s.append("E")
            elif k == "gaga":
                ust = r == 0 or b[r - 1][c] != "gaga"
                agiz = serit(x, y, *AGIZ, 7)
                s.append("*" if agiz else "^" if ust else "B")
            elif not karga(c, r - 1) or not karga(c - 1, r):
                s.append("@")                   # üst/sol kenar: ışık soldan
            elif not karga(c, r + 1) or not karga(c + 1, r):
                s.append("%")                   # alt/sağ kenar: ince çizgi
            else:
                s.append(doku(k, x, y))
        satirlar.append("".join(s))
    return tuy_uclari(satirlar, b)


def tuy_uclari(satirlar, b):
    """Kanatların dış kenarına basamaklı tüy uçları oyar (alt yarı)."""
    m = [list(s) for s in satirlar]
    for r in range(SATIR):
        if merkez(0, r)[1] < 400 or r % 3:
            continue
        for kanat, adim in (("sol_kanat", 1), ("sag_kanat", -1)):
            sira = range(SUTUN) if adim == 1 else range(SUTUN - 1, -1, -1)
            for c in sira:
                if b[r][c] == kanat:
                    for d in range(2):
                        cc = c + d * adim
                        if b[r][cc] == kanat:
                            m[r][cc] = "=" if bolge(*merkez(cc, r)) == "dal" else "."
                    if m[r][c + 2 * adim] not in ".=":
                        m[r][c + 2 * adim] = "@" if adim == 1 else "%"
                    break
    return ["".join(s) for s in m]


def doku(k, x, y):
    if k == "bas":
        if math.hypot(x - GOZ[0], y - GOZ[1]) <= 22:
            return "*"                          # gözün çevresi koyu
        return "@" if y < 50 or (y < 72 and x > 430) else "#"
    if k == "gerdan":
        return "%" if (x * 0.5 + y) % 18 < 6 else "#"
    if k == "boyun":
        return "@" if x < 400 and (x + y) % 26 < 8 else "%" if (x - y) % 30 < 5 else "#"
    if k in ("sol_kanat", "sag_kanat"):
        sag = k == "sag_kanat"
        u = x - 430 if sag else 430 - x         # oluktan dışa uzaklık
        if u < 8 and y > 230:
            return "*"                          # iki kanadın birleştiği oluk
        if y < 330:
            # Örtü tüyleri: oluktan dışa kıvrılan pul pul sıralar.
            v = y + 0.5 * u
            if v % 34 < 9:
                return "%" if sag else "@"
            return "#"
        if y < 430:
            # İkincil tüyler: aşağı ve dışa doğru uzun dilimler.
            v = u * 0.9 - (y - 330) * 0.25
            return "%" if v % 26 < 6 else "#"
        # Uçuş tüyleri: kuyruğa doğru toplanan uzun bıçaklar.
        v = u * 1.2 + (y - 430) * 0.5
        return "%" if v % 24 < 5 else "*" if y > 560 else "#"
    if k == "kuyruk":
        return "%" if abs(x - 430) % 20 < 4 else "*" if y > 600 else "#"
    return "#"


# ---- Önizleme (çekirdekteki çizimin Python ikizi) ----------------------------

HANE = {
    "0": [0b011110, 0b110011, 0b110011, 0b110111, 0b111011,
          0b110011, 0b110011, 0b110011, 0b110011, 0b011110],
    "1": [0b001100, 0b011100, 0b111100, 0b001100, 0b001100,
          0b001100, 0b001100, 0b001100, 0b001100, 0b111111],
}
RENK = {
    "#": (26, 26, 29), "%": (40, 40, 45), "@": (84, 84, 92), "*": (14, 14, 16),
    "B": (44, 44, 48), "^": (110, 110, 118), "E": (255, 40, 30),
    "=": (70, 38, 26),
}
ZEMIN = (10, 10, 18)


def ton(c):
    """Hacim: ışık soldan; sola 1.17 kat, sağa 0.74 kata iner (/256)."""
    return max(190, min(300, 300 - (c - 19) * 4))


def hane_sec(c, r):
    # Çekirdekteki gosteri::hane ile aynı 32 bitlik karıştırma (şeritsiz).
    h = (c * 374761393 + r * 668265263) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return "1" if (h >> 16) & 1 else "0"


def onizle(maske, cikti):
    from PIL import Image
    img = Image.new("RGB", (PG, PY), ZEMIN)
    px = img.load()
    for r, satir in enumerate(maske):
        for c, ch in enumerate(satir):
            if ch == ".":
                continue
            renk = RENK[ch] if ch in "=E" else tuple(min(255, v * ton(c) // 256) for v in RENK[ch])
            for gy, bitler in enumerate(HANE[hane_sec(c, r)]):
                for gx in range(6):
                    if bitler >> (5 - gx) & 1:
                        px[c * HUCRE_G + 1 + gx, r * HUCRE_Y + 1 + gy] = renk
    img.save(cikti)


# ---- Çıktı ------------------------------------------------------------------

def main():
    maskeler = {"KARGA": maske_uret(), "KARGA_SAG": maske_uret(sag=True)}
    inc = KOK / "kernel" / "gosteri" / "karga.inc"
    inc.parent.mkdir(exist_ok=True)
    with open(inc, "w", encoding="utf-8", newline="\n") as f:
        f.write("// tools/karga-uret.py tarafından üretildi; karakterler o dosyanın başında.\n")
        f.write("// KARGA: başı sola dönük; KARGA_SAG: aynı karga, başı sağa dönük.\n")
        f.write(f"constexpr int KARGA_SUTUN = {SUTUN}, KARGA_SATIR = {SATIR};\n")
        for ad, maske in maskeler.items():
            f.write(f"constexpr const char* {ad}[KARGA_SATIR] = {{\n")
            for s in maske:
                f.write(f'    "{s}",\n')
            f.write("};\n")
    print(f"{inc.relative_to(KOK)}: {SUTUN}x{SATIR}, {len(maskeler)} maske")
    if "--onizle" in sys.argv:
        for ad, maske in maskeler.items():
            cikti = KOK / "build" / f"{ad.lower()}-onizleme.png"
            onizle(maske, cikti)
            print(f"{cikti.relative_to(KOK)}")
    if "--yaz" in sys.argv:
        for maske in maskeler.values():
            print("\n".join(maske) + "\n")


if __name__ == "__main__":
    main()
