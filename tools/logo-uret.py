#!/usr/bin/env python3
"""RaidenOS'un açılış logosunu üretir: tek kelime, bitişik "RaidenOS".

    python tools/logo-uret.py            # boot/logo.inc
    python tools/logo-uret.py --onizle   # + build/logo-onizleme.png

Izgara, 0/1 haneleriyle aynı 8x12'lik hücrelerden oluşur: dikey bir çizginin
3 sütunu, yatay bir çizginin 2 satırı gözde aynı kalınlıktadır. Küçük harfler
6-17. satırlarda, büyük harfler ve 'd' 0-17. satırlarda; bütün harfler 16-17.
satırlardaki taban çizgisiyle birbirine bağlanır.

"OS" iri çizilir (5 sütun, 4 satır): dışı gri, içeriye doğru siyahlaşır.

Maske karakterleri: '.' boş, 'R' Raiden'in kırmızısı, '1'/'2'/'3' OS'nin
dıştan içe katmanları.
"""
import sys
from pathlib import Path

KOK = Path(__file__).resolve().parent.parent
SATIR = 18
TABAN = 16              # taban çizgisinin ilk satırı
BOSLUK = 2              # harfler arası, taban çizgisiyle kapanır


def tuval(g):
    return [[False] * g for _ in range(SATIR)]


def dolgu(t, x0, y0, x1, y1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            t[y][x] = True


def sil(t, x0, y0, x1, y1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            t[y][x] = False


def halka(t, x0, y0, x1, y1, v, h):
    """Köşeleri kırık dikdörtgen halka: v sütun, h satır kalınlığında."""
    dolgu(t, x0, y0, x1, y1)
    sil(t, x0 + v, y0 + h, x1 - v, y1 - h)
    for y, x in ((y0, x0), (y0, x1), (y1, x0), (y1, x1)):
        t[y][x] = False


def harf_R():
    t = tuval(15)
    dolgu(t, 0, 0, 2, 17)                       # gövde
    dolgu(t, 0, 0, 12, 1)                       # üst
    dolgu(t, 0, 8, 12, 9)                       # orta
    dolgu(t, 12, 1, 14, 8)                      # karın
    t[0][12] = t[9][12] = False
    t[1][14] = t[8][14] = False
    for i, y in enumerate(range(10, 18)):       # bacak, tabana iner
        dolgu(t, 6 + i, y, min(9 + i, 14), y)
    return t


def harf_a():
    # İki katlı: tek katlısı bu çözünürlükte 'o' gibi okunuyor.
    t = tuval(13)
    dolgu(t, 1, 6, 11, 7)                       # üst
    dolgu(t, 10, 7, 12, 17)                     # sağ kol tabana dik iner
    dolgu(t, 1, 11, 11, 12)                     # orta
    dolgu(t, 0, 12, 2, 16)                      # alt karın
    dolgu(t, 1, 16, 11, 17)                     # taban
    return t


def harf_i():
    t = tuval(3)
    dolgu(t, 0, 6, 2, 17)
    dolgu(t, 0, 1, 2, 3)                        # nokta
    return t


def harf_d():
    t = tuval(13)
    halka(t, 0, 6, 12, 17, 3, 2)
    dolgu(t, 10, 0, 12, 17)                     # uzun kol
    return t


def harf_e():
    t = tuval(13)
    halka(t, 0, 6, 12, 17, 3, 2)
    dolgu(t, 3, 11, 12, 12)                     # orta çizgi
    sil(t, 10, 13, 12, 15)                      # sağ alt açık
    return t


def harf_n():
    t = tuval(13)
    dolgu(t, 0, 6, 2, 17)
    dolgu(t, 0, 6, 11, 7)
    dolgu(t, 10, 7, 12, 17)
    return t


def harf_O():
    t = tuval(21)
    halka(t, 0, 0, 20, 17, 5, 4)
    return t


def harf_S():
    t = tuval(21)
    dolgu(t, 1, 0, 20, 3)                       # üst
    dolgu(t, 0, 1, 4, 9)                        # sol üst
    dolgu(t, 1, 7, 19, 10)                      # orta
    dolgu(t, 16, 8, 20, 16)                     # sağ alt
    dolgu(t, 0, 14, 19, 17)                     # alt
    return t


def birlestir():
    """Harfler soldan sağa; taban çizgisi aralarındaki boşluğu kapatır."""
    parcalar = [("R", harf_R()), ("R", harf_a()), ("R", harf_i()), ("R", harf_d()),
                ("R", harf_e()), ("R", harf_n()), ("O", harf_O()), ("O", harf_S())]
    g = sum(len(t[0]) for _, t in parcalar) + BOSLUK * (len(parcalar) - 1)
    dolu = tuval(g)
    tur = [[None] * g for _ in range(SATIR)]
    x = 0
    for i, (ad, t) in enumerate(parcalar):
        for r in range(SATIR):
            for c, v in enumerate(t[r]):
                if v:
                    dolu[r][x + c] = True
                    tur[r][x + c] = ad
        x += len(t[0])
        if i + 1 < len(parcalar):
            for r in range(TABAN, SATIR):       # bağ
                for c in range(BOSLUK):
                    dolu[r][x + c] = True
                    tur[r][x + c] = parcalar[i + 1][0] if ad == "O" else "R"
            x += BOSLUK
    return dolu, tur


def katmanlar(dolu, tur):
    """OS hücresinin kenara uzaklığı: 1 kenar, sonra içe doğru (en çok 3)."""
    y, g = len(dolu), len(dolu[0])

    def os_mu(r, c):
        return 0 <= r < y and 0 <= c < g and dolu[r][c] and tur[r][c] == "O"

    katman = [[0] * g for _ in range(y)]
    for r in range(y):
        for c in range(g):
            if not os_mu(r, c):
                continue
            k = 3
            for d in range(1, 3):
                if not all(os_mu(r + dy, c + dx) for dy in range(-d, d + 1) for dx in range(-d, d + 1)):
                    k = d
                    break
            katman[r][c] = k
    return katman


def maske():
    dolu, tur = birlestir()
    katman = katmanlar(dolu, tur)
    satirlar = []
    for r in range(SATIR):
        s = ""
        for c in range(len(dolu[0])):
            if not dolu[r][c]:
                s += "."
            elif tur[r][c] == "O":
                s += str(katman[r][c])
            else:
                s += "R"
        satirlar.append(s)
    return satirlar


# Karşılıkları boot/main.c: logo_rengi().
def renk(ch, r):
    if ch == "R":
        return (255 - r * 6, 48 - r * 2, 44 - r)
    return {"1": (168, 168, 178), "2": (58, 58, 66), "3": (22, 22, 28)}[ch]


def main():
    m = maske()
    inc = KOK / "boot" / "logo.inc"
    with open(inc, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* tools/logo-uret.py tarafından üretildi; harfler o dosyada düzenlenir. */\n")
        f.write(f"#define LOGO_SUTUN {len(m[0])}\n#define LOGO_SATIR {len(m)}\n")
        f.write("static const char *const LOGO[LOGO_SATIR] = {\n")
        for s in m:
            f.write(f'    "{s}",\n')
        f.write("};\n")
    print(f"{inc.relative_to(KOK)}: {len(m[0])}x{len(m)}")

    if "--onizle" in sys.argv:
        from PIL import Image, ImageDraw
        img = Image.new("RGB", (len(m[0]) * 8 + 32, len(m) * 12 + 32), (10, 10, 18))
        d = ImageDraw.Draw(img)
        for r, s in enumerate(m):
            for c, ch in enumerate(s):
                if ch != ".":
                    x, y = 16 + c * 8, 16 + r * 12
                    d.rectangle((x + 1, y + 1, x + 6, y + 10), fill=renk(ch, r))
        cikti = KOK / "build" / "logo-onizleme.png"
        img.save(cikti)
        print(cikti.relative_to(KOK))


if __name__ == "__main__":
    main()
