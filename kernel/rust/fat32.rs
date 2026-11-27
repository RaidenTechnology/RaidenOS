#![cfg_attr(not(test), no_std)]
use core::ffi::c_void;

const SEKTOR: usize = 512;
const GIRDI: usize = 32;
const SEKTOR_GIRDI: u32 = (SEKTOR / GIRDI) as u32;
const AD_AZAMI: usize = 54;
const DIZIN_SLOT_AZAMI: u32 = 65536;
const LFN_AZAMI: usize = 260;
const KUME_ALT: u32 = 65525;
const KUME_TAVAN: u32 = 0x0FFF_FFF5;
const FAT_MASKE: u32 = 0x0FFF_FFFF;
const ZINCIR_SON: u32 = 0x0FFF_FFFF;
const ZINCIR_SON_ALT: u32 = 0x0FFF_FFF8;
const NIT_SALT: u8 = 0x01;
const NIT_ETIKET: u8 = 0x08;
const NIT_DIZIN: u8 = 0x10;
const NIT_ARSIV: u8 = 0x20;
const NIT_LFN: u8 = 0x0F;
const SILINMIS: u8 = 0xE5;
const IZIN: i32 = -1;
const YOK: i32 = -2;
const GC: i32 = -5;
const VAR: i32 = -17;
const DIZIN_DEGIL: i32 = -20;
const DIZIN: i32 = -21;
const DEGER: i32 = -22;
const YER: i32 = -28;
const DOLU: i32 = -39;
type Sonuc<T> = Result<T, i32>;
type Sektor = [u8; SEKTOR];
fn le16(b: &[u8], o: usize) -> u16 {
    u16::from_le_bytes([b[o], b[o + 1]])
}
fn le32(b: &[u8], o: usize) -> u32 {
    u32::from_le_bytes([b[o], b[o + 1], b[o + 2], b[o + 3]])
}
fn yaz16(b: &mut [u8], o: usize, v: u16) {
    b[o..o + 2].copy_from_slice(&v.to_le_bytes());
}
fn yaz32(b: &mut [u8], o: usize, v: u32) {
    b[o..o + 4].copy_from_slice(&v.to_le_bytes());
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Aygit {
    baglam: *mut c_void,
    oku: extern "C" fn(*mut c_void, u64, *mut u8) -> bool,
    yaz: extern "C" fn(*mut c_void, u64, *const u8) -> bool,
    sektor: u64,
    salt: bool,
}
impl Aygit {
    fn oku(&self, lba: u64, t: &mut Sektor) -> Sonuc<()> {
        if lba < self.sektor && (self.oku)(self.baglam, lba, t.as_mut_ptr()) {
            Ok(())
        } else {
            Err(GC)
        }
    }
    fn yaz(&self, lba: u64, t: &Sektor) -> Sonuc<()> {
        if lba < self.sektor && (self.yaz)(self.baglam, lba, t.as_ptr()) {
            Ok(())
        } else {
            Err(GC)
        }
    }
}

#[repr(C)]
pub struct Birim {
    a: Aygit,
    fat_bas: u64,
    veri_bas: u64,
    fsinfo: u64,
    fat_boy: u32,
    kume_sayisi: u32,
    kume_sektor: u32,
    kok: u32,
    sonraki_bos: u32,
    fat_adet: u8,
    fsinfo_silindi: bool,
    fat_lba: u64,
    fat_tampon: Sektor,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Girdi {
    lba: u64,
    ilk_kume: u32,
    boy: u32,
    ofs: u32,
    imlec_sira: u32,
    imlec_kume: u32,
    dizin: u8,
    salt: u8,
    ad: [u8; AD_AZAMI],
    zaman: u32,
}
#[derive(Clone, Copy)]
struct Bulunan {
    ad: [u8; AD_AZAMI],
    ad_boy: usize,
    kisa: [u8; 11],
    ilk_kume: u32,
    boy: u32,
    nitelik: u8,
    bas_slot: u32,
    slot: u32,
    lba: u64,
    ofs: u32,
    zaman: u32,
    olusma: u32,
}
fn saglama(k: &[u8]) -> u8 {
    let mut t = 0u8;
    for &c in &k[..11] {
        t = t.rotate_right(1).wrapping_add(c);
    }
    t
}
fn ad_gecerli(ad: &[u8]) -> bool {
    if ad.is_empty() || ad.len() >= AD_AZAMI || ad == b"." || ad == b".." {
        return false;
    }
    let s = match core::str::from_utf8(ad) {
        Ok(s) => s,
        Err(_) => return false,
    };
    for c in s.chars() {
        let k = c as u32;
        if k < 0x20
            || (0x7F..0xA0).contains(&k)
            || c == '/'
            || c == '\\'
            || k == 0x061C
            || (0x200E..=0x200F).contains(&k)
            || (0x202A..=0x202E).contains(&k)
            || (0x2066..=0x2069).contains(&k)
        {
            return false;
        }
    }
    true
}

struct UzunAd {
    birim: [u16; LFN_AZAMI],
    beklenen: u8,
    toplam: u8,
    saglam: u8,
    bas_slot: u32,
}
impl UzunAd {
    fn yeni() -> Self {
        UzunAd { birim: [0; LFN_AZAMI], beklenen: 0, toplam: 0, saglam: 0, bas_slot: 0 }
    }
    fn sifirla(&mut self) {
        self.beklenen = 0;
        self.toplam = 0;
    }
    fn ekle(&mut self, e: &[u8], slot: u32) {
        let sira = e[0] & 0x3F;
        if e[0] & 0x40 != 0 {
            if sira == 0 || sira > 20 {
                self.sifirla();
                return;
            }
            self.toplam = sira;
            self.saglam = e[13];
            self.bas_slot = slot;
        } else if self.toplam == 0 || sira == 0 || sira + 1 != self.beklenen || e[13] != self.saglam {
            self.sifirla();
            return;
        }
        self.beklenen = sira;
        const YERLER: [usize; 13] = [1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30];
        let taban = (sira as usize - 1) * 13;
        for (i, &o) in YERLER.iter().enumerate() {
            self.birim[taban + i] = le16(e, o);
        }
    }
    fn coz(&self, kisa: &[u8], ad: &mut [u8; AD_AZAMI]) -> Option<usize> {
        if self.toplam == 0 || self.beklenen != 1 || self.saglam != saglama(kisa) {
            return None;
        }
        let tavan = self.toplam as usize * 13;
        let mut n = 0;
        while n < tavan && self.birim[n] != 0 && self.birim[n] != 0xFFFF {
            n += 1;
        }
        let mut boy = 0;
        for c in char::decode_utf16(self.birim[..n].iter().copied()) {
            let c = c.ok()?;
            let u = c.len_utf8();
            if boy + u >= AD_AZAMI {
                return None;
            }
            c.encode_utf8(&mut ad[boy..]);
            boy += u;
        }
        Some(boy)
    }
}
fn kisa_ad(e: &[u8], ad: &mut [u8; AD_AZAMI]) -> usize {
    let bayrak = e[12];
    let mut n = 0;
    let mut yaz = |c: u8, kucuk: bool| {
        ad[n] = if kucuk { c.to_ascii_lowercase() } else { c };
        n += 1;
    };
    for &c in &e[0..8] {
        if c == b' ' {
            break;
        }
        if c >= 0x80 || c == 0x05 {
            return 0;
        }
        yaz(c, bayrak & 0x08 != 0);
    }
    if e[8] != b' ' {
        yaz(b'.', false);
        for &c in &e[8..11] {
            if c == b' ' {
                break;
            }
            if c >= 0x80 {
                return 0;
            }
            yaz(c, bayrak & 0x10 != 0);
        }
    }
    n
}

struct Dongu {
    kontrol: u32,
    adim: u32,
    sinir: u32,
}
impl Dongu {
    fn yeni(k: u32) -> Self {
        Dongu { kontrol: k, adim: 0, sinir: 1 }
    }
    fn gor(&mut self, k: u32) -> bool {
        if k == self.kontrol {
            return true;
        }
        self.adim += 1;
        if self.adim == self.sinir {
            self.kontrol = k;
            self.adim = 0;
            self.sinir = self.sinir.saturating_mul(2);
        }
        false
    }
}

struct Gezgin {
    dongu: Dongu,
    kume: u32,
    sek: u32,
    slot: u32,
    lba: u64,
    tampon: Sektor,
}
impl Gezgin {
    fn yeni(b: &Birim, dizin: u32) -> Sonuc<Gezgin> {
        if !b.gecerli(dizin) {
            return Err(GC);
        }
        let mut g = Gezgin { dongu: Dongu::yeni(dizin), kume: dizin, sek: 0, slot: 0, lba: b.kume_lba(dizin), tampon: [0; SEKTOR] };
        b.a.oku(g.lba, &mut g.tampon)?;
        Ok(g)
    }
    fn ofs(&self) -> usize {
        (self.slot % SEKTOR_GIRDI) as usize * GIRDI
    }
    fn girdi(&self) -> &[u8] {
        let o = self.ofs();
        &self.tampon[o..o + GIRDI]
    }
    fn ilerle(&mut self, b: &mut Birim) -> Sonuc<bool> {
        if self.slot + 1 >= DIZIN_SLOT_AZAMI {
            return if b.sonraki(self.kume)?.is_some() { Err(GC) } else { Ok(false) };
        }
        self.slot += 1;
        if self.slot % SEKTOR_GIRDI != 0 {
            return Ok(true);
        }
        self.sek += 1;
        if self.sek == b.kume_sektor {
            match b.sonraki(self.kume)? {
                Some(k) => {
                    if self.dongu.gor(k) {
                        return Err(GC);
                    }
                    self.kume = k;
                    self.sek = 0;
                }
                None => return Ok(false),
            }
        }
        self.lba = b.kume_lba(self.kume) + self.sek as u64;
        b.a.oku(self.lba, &mut self.tampon)?;
        Ok(true)
    }
}

struct Cozum {
    ust: u32,
    bulunan: Option<Bulunan>,
    ad_bas: usize,
    ad_son: usize,
}
impl Birim {
    fn gecerli(&self, k: u32) -> bool {
        k >= 2 && (k as u64) < self.kume_sayisi as u64 + 2
    }
    fn kume_lba(&self, k: u32) -> u64 {
        self.veri_bas + (k as u64 - 2) * self.kume_sektor as u64
    }
    fn fat_getir(&mut self, lba: u64) -> Sonuc<()> {
        if self.fat_lba == lba {
            return Ok(());
        }
        self.fat_lba = u64::MAX;
        let mut t = [0u8; SEKTOR];
        self.a.oku(lba, &mut t)?;
        self.fat_tampon = t;
        self.fat_lba = lba;
        Ok(())
    }
    fn fat_oku(&mut self, k: u32) -> Sonuc<u32> {
        if !self.gecerli(k) {
            return Err(GC);
        }
        self.fat_getir(self.fat_bas + k as u64 * 4 / SEKTOR as u64)?;
        Ok(le32(&self.fat_tampon, (k as usize * 4) % SEKTOR) & FAT_MASKE)
    }
    fn fat_yaz(&mut self, k: u32, deger: u32) -> Sonuc<()> {
        if !self.gecerli(k) {
            return Err(GC);
        }
        let lba = self.fat_bas + k as u64 * 4 / SEKTOR as u64;
        self.fat_getir(lba)?;
        let o = (k as usize * 4) % SEKTOR;
        let v = (le32(&self.fat_tampon, o) & !FAT_MASKE) | (deger & FAT_MASKE);
        yaz32(&mut self.fat_tampon, o, v);
        let t = self.fat_tampon;
        for i in 0..self.fat_adet as u64 {
            if let Err(h) = self.a.yaz(lba + i * self.fat_boy as u64, &t) {
                self.fat_lba = u64::MAX;
                return Err(h);
            }
        }
        Ok(())
    }
    fn sonraki(&mut self, k: u32) -> Sonuc<Option<u32>> {
        let v = self.fat_oku(k)?;
        if v >= ZINCIR_SON_ALT {
            Ok(None)
        } else if self.gecerli(v) {
            Ok(Some(v))
        } else {
            Err(GC)
        }
    }
    fn yazilabilir(&mut self) -> Sonuc<()> {
        if self.a.salt {
            return Err(IZIN);
        }
        if self.fsinfo != 0 && !self.fsinfo_silindi {
            let mut t = [0u8; SEKTOR];
            self.a.oku(self.fsinfo, &mut t)?;
            if le32(&t, 0) == 0x4161_5252 && le32(&t, 484) == 0x6141_7272 {
                yaz32(&mut t, 488, 0xFFFF_FFFF);
                yaz32(&mut t, 492, 0xFFFF_FFFF);
                self.a.yaz(self.fsinfo, &t)?;
            }
            self.fsinfo_silindi = true;
        }
        Ok(())
    }
    fn kume_al(&mut self) -> Sonuc<u32> {
        let n = self.kume_sayisi;
        let bas = if self.gecerli(self.sonraki_bos) { self.sonraki_bos - 2 } else { 0 };
        for i in 0..n {
            let k = (bas as u64 + i as u64) % n as u64;
            let k = k as u32 + 2;
            if self.fat_oku(k)? == 0 {
                self.fat_yaz(k, ZINCIR_SON)?;
                self.sonraki_bos = k.wrapping_add(1);
                return Ok(k);
            }
        }
        Err(YER)
    }
    fn kume_sifirla(&mut self, k: u32) -> Sonuc<()> {
        let t = [0u8; SEKTOR];
        let lba = self.kume_lba(k);
        for i in 0..self.kume_sektor as u64 {
            self.a.yaz(lba + i, &t)?;
        }
        Ok(())
    }
    fn zincir_birak(&mut self, ilk: u32) -> Sonuc<()> {
        let mut k = ilk;
        for _ in 0..=self.kume_sayisi {
            if !self.gecerli(k) {
                return Ok(());
            }
            let v = self.fat_oku(k)?;
            if v == 0 {
                return Ok(());
            }
            self.fat_yaz(k, 0)?;
            if v >= ZINCIR_SON_ALT {
                return Ok(());
            }
            k = v;
        }
        Ok(())
    }
    fn dizin_gez<F: FnMut(&Bulunan) -> bool>(&mut self, dizin: u32, mut f: F) -> Sonuc<bool> {
        let mut g = Gezgin::yeni(self, dizin)?;
        let mut u = UzunAd::yeni();
        loop {
            let e = g.girdi();
            match e[0] {
                0 => return Ok(false),
                SILINMIS => u.sifirla(),
                _ => {
                    let nit = e[11];
                    if nit & 0x3F == NIT_LFN {
                        u.ekle(e, g.slot);
                    } else if nit & NIT_ETIKET != 0 {
                        u.sifirla();
                    } else {
                        let mut b = Bulunan {
                            ad: [0; AD_AZAMI],
                            ad_boy: 0,
                            kisa: [0; 11],
                            ilk_kume: ((le16(e, 20) as u32) << 16 | le16(e, 26) as u32) & FAT_MASKE,
                            boy: le32(e, 28),
                            nitelik: nit,
                            bas_slot: g.slot,
                            slot: g.slot,
                            lba: g.lba,
                            ofs: g.ofs() as u32,
                            zaman: (le16(e, 24) as u32) << 16 | le16(e, 22) as u32,
                            olusma: (le16(e, 16) as u32) << 16 | le16(e, 14) as u32,
                        };
                        b.kisa.copy_from_slice(&e[..11]);
                        let uzun = u.coz(&e[..11], &mut b.ad);
                        match uzun {
                            Some(n) => {
                                b.ad_boy = n;
                                b.bas_slot = u.bas_slot;
                            }
                            None => {
                                b.ad = [0; AD_AZAMI];
                                b.ad_boy = kisa_ad(e, &mut b.ad);
                            }
                        }
                        if !ad_gecerli(&b.ad[..b.ad_boy]) {
                            b.ad = [0; AD_AZAMI];
                            b.ad_boy = 0;
                        }
                        u.sifirla();
                        if f(&b) {
                            return Ok(true);
                        }
                    }
                }
            }
            if !g.ilerle(self)? {
                return Ok(false);
            }
        }
    }
    fn ara(&mut self, dizin: u32, ad: &[u8]) -> Sonuc<Option<Bulunan>> {
        let mut sonuc = None;
        self.dizin_gez(dizin, |b| {
            if b.ad_boy != 0 && b.ad[..b.ad_boy].eq_ignore_ascii_case(ad) {
                sonuc = Some(*b);
                true
            } else {
                false
            }
        })?;
        Ok(sonuc)
    }
    fn coz(&mut self, yol: &[u8]) -> Sonuc<Cozum> {
        let mut c = Cozum { ust: self.kok, bulunan: None, ad_bas: 0, ad_son: 0 };
        let mut i = if yol.first() == Some(&b'/') { 1 } else { 0 };
        let mut dizin = self.kok;
        let mut ilk = true;
        while i < yol.len() {
            let mut j = i;
            while j < yol.len() && yol[j] != b'/' {
                j += 1;
            }
            let ad = &yol[i..j];
            if !ad_gecerli(ad) {
                return Err(DEGER);
            }
            if !ilk {
                match c.bulunan {
                    None => return Err(YOK),
                    Some(b) if b.nitelik & NIT_DIZIN == 0 => return Err(DIZIN_DEGIL),
                    Some(b) => dizin = b.ilk_kume,
                }
            }
            ilk = false;
            c.ust = dizin;
            c.ad_bas = i;
            c.ad_son = j;
            c.bulunan = self.ara(dizin, ad)?;
            i = j + 1;
        }
        Ok(c)
    }
    fn kisa_var(&mut self, dizin: u32, kisa: &[u8; 11]) -> Sonuc<bool> {
        self.dizin_gez(dizin, |b| &b.kisa == kisa)
    }
    fn kisa_uret(&mut self, dizin: u32, ad: &[u8]) -> Sonuc<[u8; 11]> {
        const HEX: &[u8; 16] = b"0123456789ABCDEF";
        let nokta = ad.iter().rposition(|&c| c == b'.');
        let (govde, uzanti) = match nokta {
            Some(p) if p > 0 => (&ad[..p], &ad[p + 1..]),
            _ => (ad, &ad[ad.len()..]),
        };
        let temiz = |c: u8| -> Option<u8> {
            if c.is_ascii_alphanumeric() {
                Some(c.to_ascii_uppercase())
            } else if c >= 0x80 || c == b' ' || c == b'.' {
                None
            } else {
                Some(b'_')
            }
        };
        let mut k = [b' '; 11];
        k[..2].fill(b'_');
        for (y, c) in k[..2].iter_mut().zip(govde.iter().filter_map(|&c| temiz(c))) {
            *y = c;
        }
        for (y, c) in k[8..].iter_mut().zip(uzanti.iter().filter_map(|&c| temiz(c))) {
            *y = c;
        }
        let ozet = ad.iter().fold(0x811C_9DC5u32, |h, &c| (h ^ c as u32).wrapping_mul(0x0100_0193));
        k[6] = b'~';
        k[7] = b'1';
        for deneme in 0..1024u32 {
            let h = ozet.wrapping_add(deneme);
            for i in 0..4 {
                k[2 + i] = HEX[(h >> (12 - 4 * i) & 15) as usize];
            }
            if !self.kisa_var(dizin, &k)? {
                return Ok(k);
            }
        }
        Err(YER)
    }
    fn slot_konum(&mut self, dizin: u32, slot: u32) -> Sonuc<(u64, usize)> {
        let kume_slot = self.kume_sektor * SEKTOR_GIRDI;
        let mut k = dizin;
        for _ in 0..slot / kume_slot {
            k = self.sonraki(k)?.ok_or(GC)?;
        }
        let ic = slot % kume_slot;
        Ok((self.kume_lba(k) + (ic / SEKTOR_GIRDI) as u64, (ic % SEKTOR_GIRDI) as usize * GIRDI))
    }
    fn slot_yaz(&mut self, dizin: u32, slot: u32, e: &[u8; GIRDI]) -> Sonuc<()> {
        let (lba, o) = self.slot_konum(dizin, slot)?;
        let mut t = [0u8; SEKTOR];
        self.a.oku(lba, &mut t)?;
        t[o..o + GIRDI].copy_from_slice(e);
        self.a.yaz(lba, &t)
    }
    fn slot_isaretle(&mut self, dizin: u32, slot: u32, deger: u8) -> Sonuc<()> {
        let (lba, o) = self.slot_konum(dizin, slot)?;
        let mut t = [0u8; SEKTOR];
        self.a.oku(lba, &mut t)?;
        t[o] = deger;
        self.a.yaz(lba, &t)
    }
    fn bos_slot_ara(&mut self, dizin: u32, adet: u32) -> Sonuc<(u32, bool)> {
        loop {
            let mut g = Gezgin::yeni(self, dizin)?;
            let mut seri = 0u32;
            let mut bas = 0u32;
            let son_kume;
            loop {
                let c = g.girdi()[0];
                if c == 0 {
                    if seri == 0 {
                        bas = g.slot;
                    }
                    if self.dizin_slot_sayisi(dizin)? - bas >= adet {
                        return Ok((bas, true));
                    }
                    son_kume = self.zincir_sonu(g.kume)?;
                    break;
                }
                if c == SILINMIS {
                    if seri == 0 {
                        bas = g.slot;
                    }
                    seri += 1;
                    if seri >= adet {
                        return Ok((bas, false));
                    }
                } else {
                    seri = 0;
                }
                let k = g.kume;
                if !g.ilerle(self)? {
                    son_kume = k;
                    break;
                }
            }
            if self.dizin_slot_sayisi(dizin)? + self.kume_sektor * SEKTOR_GIRDI > DIZIN_SLOT_AZAMI {
                return Err(YER);
            }
            let yeni = self.kume_al()?;
            if let Err(h) = self.kume_sifirla(yeni).and_then(|_| self.fat_yaz(son_kume, yeni)) {
                let _ = self.fat_yaz(yeni, 0);
                return Err(h);
            }
        }
    }
    fn zincir_sonu(&mut self, k: u32) -> Sonuc<u32> {
        let mut k = k;
        let mut d = Dongu::yeni(k);
        loop {
            match self.sonraki(k)? {
                Some(s) if d.gor(s) => return Err(GC),
                Some(s) => k = s,
                None => return Ok(k),
            }
        }
    }
    fn dizin_slot_sayisi(&mut self, dizin: u32) -> Sonuc<u32> {
        let tavan = DIZIN_SLOT_AZAMI / (self.kume_sektor * SEKTOR_GIRDI) + 1;
        let mut k = dizin;
        let mut n = 1u32;
        while let Some(s) = self.sonraki(k)? {
            n += 1;
            if n > tavan {
                return Err(GC);
            }
            k = s;
        }
        Ok(n * self.kume_sektor * SEKTOR_GIRDI)
    }
    fn girdi_yaz(&mut self, ust: u32, ad: &[u8], nitelik: u8, ilk: u32, olusma: u32, yazma: u32) -> Sonuc<Girdi> {
        let s = core::str::from_utf8(ad).map_err(|_| DEGER)?;
        let mut birim = [0u16; LFN_AZAMI];
        let mut n = 0;
        for u in s.encode_utf16() {
            if n >= 255 {
                return Err(DEGER);
            }
            birim[n] = u;
            n += 1;
        }
        let parca = n.div_ceil(13);
        let kisa = self.kisa_uret(ust, ad)?;
        let toplam = parca as u32 + 1;
        let (bas, sonda) = self.bos_slot_ara(ust, toplam)?;
        let son = bas + toplam - 1;
        if sonda && son + 1 < self.dizin_slot_sayisi(ust)? {
            self.slot_isaretle(ust, son + 1, 0)?;
        }
        let sag = saglama(&kisa);
        const YERLER: [usize; 13] = [1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30];
        for i in 0..parca {
            let sira = parca - i;
            let mut e = [0u8; GIRDI];
            e[0] = sira as u8 | if i == 0 { 0x40 } else { 0 };
            e[11] = NIT_LFN;
            e[13] = sag;
            for (j, &o) in YERLER.iter().enumerate() {
                let p = (sira - 1) * 13 + j;
                let v = match p.cmp(&n) {
                    core::cmp::Ordering::Less => birim[p],
                    core::cmp::Ordering::Equal => 0,
                    core::cmp::Ordering::Greater => 0xFFFF,
                };
                yaz16(&mut e, o, v);
            }
            self.slot_yaz(ust, bas + i as u32, &e)?;
        }
        let mut e = [0u8; GIRDI];
        e[..11].copy_from_slice(&kisa);
        e[11] = nitelik;
        yaz16(&mut e, 14, olusma as u16);
        yaz16(&mut e, 16, (olusma >> 16) as u16);
        yaz16(&mut e, 18, (yazma >> 16) as u16);
        yaz16(&mut e, 20, (ilk >> 16) as u16);
        yaz16(&mut e, 22, yazma as u16);
        yaz16(&mut e, 24, (yazma >> 16) as u16);
        yaz16(&mut e, 26, ilk as u16);
        self.slot_yaz(ust, son, &e)?;
        let (lba, o) = self.slot_konum(ust, son)?;
        let mut g = Girdi {
            lba,
            ilk_kume: ilk,
            boy: 0,
            ofs: o as u32,
            imlec_sira: 0,
            imlec_kume: ilk,
            dizin: (nitelik & NIT_DIZIN != 0) as u8,
            salt: 0,
            ad: [0; AD_AZAMI],
            zaman: yazma,
        };
        g.ad[..ad.len()].copy_from_slice(ad);
        Ok(g)
    }
    fn girdi_guncelle(&mut self, g: &Girdi) -> Sonuc<()> {
        let mut t = [0u8; SEKTOR];
        self.a.oku(g.lba, &mut t)?;
        let o = g.ofs as usize;
        yaz16(&mut t, o + 18, (g.zaman >> 16) as u16);
        yaz16(&mut t, o + 20, (g.ilk_kume >> 16) as u16);
        yaz16(&mut t, o + 22, g.zaman as u16);
        yaz16(&mut t, o + 24, (g.zaman >> 16) as u16);
        yaz16(&mut t, o + 26, g.ilk_kume as u16);
        yaz32(&mut t, o + 28, g.boy);
        self.a.yaz(g.lba, &t)
    }
    fn dizin_bos(&mut self, dizin: u32) -> Sonuc<bool> {
        let dolu = self.dizin_gez(dizin, |b| &b.kisa != b".          " && &b.kisa != b"..         ")?;
        Ok(!dolu)
    }
    fn kume_bul(&mut self, g: &mut Girdi, sira: u32) -> Sonuc<u32> {
        if g.imlec_kume == 0 || sira < g.imlec_sira || !self.gecerli(g.imlec_kume) {
            if !self.gecerli(g.ilk_kume) {
                return Err(GC);
            }
            g.imlec_kume = g.ilk_kume;
            g.imlec_sira = 0;
        }
        let mut d = Dongu::yeni(g.imlec_kume);
        while g.imlec_sira < sira {
            let k = self.sonraki(g.imlec_kume)?.ok_or(GC)?;
            if d.gor(k) {
                return Err(GC);
            }
            g.imlec_kume = k;
            g.imlec_sira += 1;
        }
        Ok(g.imlec_kume)
    }
    fn oku(&mut self, g: &mut Girdi, konum: u64, hedef: &mut [u8]) -> Sonuc<usize> {
        if g.dizin != 0 {
            return Err(DIZIN);
        }
        if konum >= g.boy as u64 {
            return Ok(0);
        }
        let kume_bayt = self.kume_sektor as u64 * SEKTOR as u64;
        let kac = ((g.boy as u64 - konum).min(hedef.len() as u64)) as usize;
        let mut yapilan = 0usize;
        while yapilan < kac {
            let k = konum + yapilan as u64;
            let kume = self.kume_bul(g, (k / kume_bayt) as u32)?;
            let lba = self.kume_lba(kume) + (k % kume_bayt) / SEKTOR as u64;
            let ic = (k % SEKTOR as u64) as usize;
            let n = (SEKTOR - ic).min(kac - yapilan);
            let mut t = [0u8; SEKTOR];
            self.a.oku(lba, &mut t)?;
            hedef[yapilan..yapilan + n].copy_from_slice(&t[ic..ic + n]);
            yapilan += n;
        }
        Ok(yapilan)
    }
    fn ekle(&mut self, g: &mut Girdi, kaynak: &[u8]) -> Sonuc<usize> {
        if g.dizin != 0 {
            return Err(DIZIN);
        }
        self.yazilabilir()?;
        if kaynak.len() as u64 > u32::MAX as u64 - g.boy as u64 {
            return Err(YER);
        }
        let kume_bayt = self.kume_sektor as u64 * SEKTOR as u64;
        let mut boy = g.boy as u64;
        let mut ilk = g.ilk_kume;
        let mut son = if boy == 0 {
            0
        } else {
            self.kume_bul(g, ((boy - 1) / kume_bayt) as u32)?
        };
        let mut yazilan = 0usize;
        let mut hata = 0;
        while yazilan < kaynak.len() {
            if boy % kume_bayt == 0 {
                let yeni = match self.kume_al() {
                    Ok(k) => k,
                    Err(h) => {
                        hata = h;
                        break;
                    }
                };
                let n = (kume_bayt as usize).min(kaynak.len() - yazilan);
                if let Err(h) = self.kume_doldur(yeni, 0, &kaynak[yazilan..yazilan + n]) {
                    let _ = self.fat_yaz(yeni, 0);
                    hata = h;
                    break;
                }
                let bag = if ilk == 0 { Ok(()) } else { self.fat_yaz(son, yeni) };
                if let Err(h) = bag {
                    let _ = self.fat_yaz(yeni, 0);
                    hata = h;
                    break;
                }
                if ilk == 0 {
                    ilk = yeni;
                }
                son = yeni;
                yazilan += n;
                boy += n as u64;
            } else {
                let ic = boy % kume_bayt;
                let n = ((kume_bayt - ic) as usize).min(kaynak.len() - yazilan);
                if let Err(h) = self.kume_doldur(son, ic as usize, &kaynak[yazilan..yazilan + n]) {
                    hata = h;
                    break;
                }
                yazilan += n;
                boy += n as u64;
            }
        }
        if yazilan != 0 {
            g.ilk_kume = ilk;
            g.boy = boy as u32;
            g.imlec_kume = son;
            g.imlec_sira = ((boy - 1) / kume_bayt) as u32;
            g.zaman = simdi();
            self.girdi_guncelle(g)?;
        }
        if yazilan == 0 && hata != 0 {
            return Err(hata);
        }
        Ok(yazilan)
    }
    fn kume_doldur(&mut self, kume: u32, ic: usize, veri: &[u8]) -> Sonuc<()> {
        let taban = self.kume_lba(kume);
        let mut yapilan = 0;
        while yapilan < veri.len() {
            let k = ic + yapilan;
            let lba = taban + (k / SEKTOR) as u64;
            let s_ic = k % SEKTOR;
            let n = (SEKTOR - s_ic).min(veri.len() - yapilan);
            let mut t = [0u8; SEKTOR];
            if n < SEKTOR {
                self.a.oku(lba, &mut t)?;
            }
            t[s_ic..s_ic + n].copy_from_slice(&veri[yapilan..yapilan + n]);
            self.a.yaz(lba, &t)?;
            yapilan += n;
        }
        Ok(())
    }
    fn kirp(&mut self, g: &mut Girdi) -> Sonuc<()> {
        if g.dizin != 0 {
            return Err(DIZIN);
        }
        self.yazilabilir()?;
        let eski = g.ilk_kume;
        g.ilk_kume = 0;
        g.boy = 0;
        g.imlec_kume = 0;
        g.imlec_sira = 0;
        g.zaman = simdi();
        self.girdi_guncelle(g)?;
        if eski != 0 {
            self.zincir_birak(eski)?;
        }
        Ok(())
    }
    fn olustur(&mut self, yol: &[u8], dizin: bool) -> Sonuc<Girdi> {
        self.yazilabilir()?;
        let c = self.coz(yol)?;
        if c.ad_son == 0 {
            return Err(DIZIN);
        }
        if c.bulunan.is_some() {
            return Err(VAR);
        }
        let ad = &yol[c.ad_bas..c.ad_son];
        let z = simdi();
        if !dizin {
            return self.girdi_yaz(c.ust, ad, NIT_ARSIV, 0, z, z);
        }
        let k = self.kume_al()?;
        if let Err(h) = self.dizin_hazirla(k, c.ust, z) {
            let _ = self.fat_yaz(k, 0);
            return Err(h);
        }
        match self.girdi_yaz(c.ust, ad, NIT_DIZIN, k, z, z) {
            Ok(g) => Ok(g),
            Err(h) => {
                let _ = self.fat_yaz(k, 0);
                Err(h)
            }
        }
    }
    fn dizin_hazirla(&mut self, k: u32, ust: u32, z: u32) -> Sonuc<()> {
        self.kume_sifirla(k)?;
        let mut t = [0u8; SEKTOR];
        let mut nokta = |o: usize, ad: &[u8], kume: u32| {
            t[o..o + 11].fill(b' ');
            t[o..o + ad.len()].copy_from_slice(ad);
            t[o + 11] = NIT_DIZIN;
            yaz16(&mut t, o + 14, z as u16);
            yaz16(&mut t, o + 16, (z >> 16) as u16);
            yaz16(&mut t, o + 18, (z >> 16) as u16);
            yaz16(&mut t, o + 20, (kume >> 16) as u16);
            yaz16(&mut t, o + 22, z as u16);
            yaz16(&mut t, o + 24, (z >> 16) as u16);
            yaz16(&mut t, o + 26, kume as u16);
        };
        nokta(0, b".", k);
        nokta(GIRDI, b"..", if ust == self.kok { 0 } else { ust });
        self.a.yaz(self.kume_lba(k), &t)
    }
    fn sil(&mut self, yol: &[u8]) -> Sonuc<()> {
        self.yazilabilir()?;
        let c = self.coz(yol)?;
        if c.ad_son == 0 {
            return Err(IZIN);
        }
        let b = c.bulunan.ok_or(YOK)?;
        if b.nitelik & NIT_DIZIN != 0 {
            if !self.dizin_bos(b.ilk_kume)? {
                return Err(DOLU);
            }
        } else if b.nitelik & NIT_SALT != 0 {
            return Err(IZIN);
        }
        self.slot_isaretle(c.ust, b.slot, SILINMIS)?;
        for s in b.bas_slot..b.slot {
            self.slot_isaretle(c.ust, s, SILINMIS)?;
        }
        if b.ilk_kume != 0 {
            self.zincir_birak(b.ilk_kume)?;
        }
        Ok(())
    }
    fn adlandir(&mut self, yol: &[u8], yeni: &[u8]) -> Sonuc<()> {
        self.yazilabilir()?;
        if !ad_gecerli(yeni) {
            return Err(DEGER);
        }
        let c = self.coz(yol)?;
        if c.ad_son == 0 {
            return Err(IZIN);
        }
        let b = c.bulunan.ok_or(YOK)?;
        let v = self.ara(c.ust, yeni)?;
        self.yer_degistir(c.ust, &b, c.ust, yeni, v)
    }
    fn tasi(&mut self, yol: &[u8], hedef: &[u8]) -> Sonuc<()> {
        self.yazilabilir()?;
        let c = self.coz(yol)?;
        if c.ad_son == 0 {
            return Err(IZIN);
        }
        let b = c.bulunan.ok_or(YOK)?;
        let h = self.coz(hedef)?;
        if h.ad_son == 0 {
            return Err(VAR);
        }
        if b.nitelik & NIT_DIZIN != 0 && h.ust != c.ust {
            let mut d = h.ust;
            let mut adim = 0u64;
            while d != self.kok {
                if d == b.ilk_kume {
                    return Err(DEGER);
                }
                adim += 1;
                if adim > self.kume_sayisi as u64 {
                    return Err(GC);
                }
                d = self.ust_kume(d)?;
            }
        }
        self.yer_degistir(c.ust, &b, h.ust, &hedef[h.ad_bas..h.ad_son], h.bulunan)
    }
    fn yer_degistir(&mut self, ust: u32, b: &Bulunan, hedef_ust: u32, ad: &[u8], var: Option<Bulunan>) -> Sonuc<()> {
        if b.nitelik & NIT_SALT != 0 {
            return Err(IZIN);
        }
        if let Some(v) = var {
            if hedef_ust != ust || v.slot != b.slot {
                return Err(VAR);
            }
        }
        let dizin = b.nitelik & NIT_DIZIN != 0;
        let mut g = self.girdi_yaz(hedef_ust, ad, b.nitelik, b.ilk_kume, b.olusma, b.zaman)?;
        g.boy = if dizin { 0 } else { b.boy };
        self.girdi_guncelle(&g)?;
        if dizin && hedef_ust != ust {
            self.ust_yaz(b.ilk_kume, hedef_ust)?;
        }
        self.slot_isaretle(ust, b.slot, SILINMIS)?;
        for s in b.bas_slot..b.slot {
            self.slot_isaretle(ust, s, SILINMIS)?;
        }
        Ok(())
    }
    fn ust_kume(&mut self, d: u32) -> Sonuc<u32> {
        if !self.gecerli(d) {
            return Err(GC);
        }
        let mut t = [0u8; SEKTOR];
        self.a.oku(self.kume_lba(d), &mut t)?;
        let k = ((le16(&t, GIRDI + 20) as u32) << 16 | le16(&t, GIRDI + 26) as u32) & FAT_MASKE;
        Ok(if k == 0 { self.kok } else { k })
    }
    fn ust_yaz(&mut self, d: u32, ust: u32) -> Sonuc<()> {
        if !self.gecerli(d) {
            return Err(GC);
        }
        let lba = self.kume_lba(d);
        let mut t = [0u8; SEKTOR];
        self.a.oku(lba, &mut t)?;
        let k = if ust == self.kok { 0 } else { ust };
        yaz16(&mut t, GIRDI + 20, (k >> 16) as u16);
        yaz16(&mut t, GIRDI + 26, k as u16);
        self.a.yaz(lba, &t)
    }
    fn girdi_bulunandan(&self, b: &Bulunan) -> Girdi {
        Girdi {
            lba: b.lba,
            ilk_kume: b.ilk_kume,
            boy: if b.nitelik & NIT_DIZIN != 0 { 0 } else { b.boy },
            ofs: b.ofs,
            imlec_sira: 0,
            imlec_kume: b.ilk_kume,
            dizin: (b.nitelik & NIT_DIZIN != 0) as u8,
            salt: (b.nitelik & NIT_SALT != 0) as u8,
            ad: b.ad,
            zaman: b.zaman,
        }
    }
    fn kok_girdi(&self) -> Girdi {
        Girdi { lba: 0, ilk_kume: self.kok, boy: 0, ofs: 0, imlec_sira: 0, imlec_kume: self.kok, dizin: 1, salt: 0, ad: [0; AD_AZAMI], zaman: 0 }
    }
    fn bul(&mut self, yol: &[u8]) -> Sonuc<Girdi> {
        let c = self.coz(yol)?;
        if c.ad_son == 0 {
            return Ok(self.kok_girdi());
        }
        let b = c.bulunan.ok_or(YOK)?;
        Ok(self.girdi_bulunandan(&b))
    }
    fn dizin_oku(&mut self, yol: &[u8], sira: u64) -> Sonuc<Option<Girdi>> {
        let d = self.bul(yol)?;
        if d.dizin == 0 {
            return Err(DIZIN_DEGIL);
        }
        let mut kalan = sira;
        let mut sonuc = None;
        self.dizin_gez(d.ilk_kume, |b| {
            if b.ad_boy == 0 {
                return false;
            }
            if kalan == 0 {
                sonuc = Some(*b);
                return true;
            }
            kalan -= 1;
            false
        })?;
        Ok(sonuc.map(|b| self.girdi_bulunandan(&b)))
    }
}
fn bpb_oku(b: &mut Birim, s: &Sektor, taban: u64, azami: u64) -> Sonuc<()> {
    if s[510] != 0x55 || s[511] != 0xAA {
        return Err(GC);
    }
    let bayt = le16(s, 11);
    let sek_kume = s[13] as u32;
    let ayrilmis = le16(s, 14) as u64;
    let fat_adet = s[16];
    let kok_girdi = le16(s, 17);
    let top16 = le16(s, 19);
    let fat16 = le16(s, 22);
    let top32 = le32(s, 32) as u64;
    let fat_boy = le32(s, 36);
    let kok = le32(s, 44);
    let fsinfo = le16(s, 48) as u64;
    if bayt as usize != SEKTOR
        || sek_kume == 0
        || !sek_kume.is_power_of_two()
        || ayrilmis == 0
        || !(1..=2).contains(&fat_adet)
        || kok_girdi != 0
        || top16 != 0
        || fat16 != 0
        || top32 == 0
        || top32 > azami
        || fat_boy == 0
    {
        return Err(GC);
    }
    let meta = ayrilmis + fat_adet as u64 * fat_boy as u64;
    if meta >= top32 {
        return Err(GC);
    }
    let kumeler = (top32 - meta) / sek_kume as u64;
    if kumeler < KUME_ALT as u64 || kumeler > KUME_TAVAN as u64 {
        return Err(GC);
    }
    if fat_boy as u64 * (SEKTOR as u64 / 4) < kumeler + 2 {
        return Err(GC);
    }
    b.fat_bas = taban + ayrilmis;
    b.veri_bas = taban + meta;
    b.fat_boy = fat_boy;
    b.kume_sayisi = kumeler as u32;
    b.kume_sektor = sek_kume;
    b.kok = kok;
    b.fat_adet = fat_adet;
    b.fsinfo = if fsinfo != 0 && fsinfo != 0xFFFF && fsinfo < ayrilmis { taban + fsinfo } else { 0 };
    if !b.gecerli(kok) {
        return Err(GC);
    }
    Ok(())
}
#[no_mangle]
pub extern "C" fn fat32_birim_boy() -> usize {
    core::mem::size_of::<Birim>()
}
#[no_mangle]
pub extern "C" fn fat32_girdi_boy() -> usize {
    core::mem::size_of::<Girdi>()
}
#[no_mangle]
pub unsafe extern "C" fn fat32_bagla(b: *mut Birim, a: *const Aygit) -> i32 {
    let a = *a;
    let bb = &mut *b;
    bb.a = a;
    bb.fat_lba = u64::MAX;
    bb.fsinfo_silindi = false;
    bb.sonraki_bos = 2;
    let mut s = [0u8; SEKTOR];
    if let Err(h) = a.oku(0, &mut s) {
        return h;
    }
    if bpb_oku(bb, &s, 0, a.sektor).is_ok() {
        return 0;
    }
    if s[510] != 0x55 || s[511] != 0xAA {
        return GC;
    }
    for i in 0..4 {
        let o = 446 + i * 16;
        if s[o + 4] != 0x0B && s[o + 4] != 0x0C {
            continue;
        }
        let bas = le32(&s, o + 8) as u64;
        let boy = le32(&s, o + 12) as u64;
        if bas == 0 || boy == 0 || bas >= a.sektor || boy > a.sektor - bas {
            continue;
        }
        let mut p = [0u8; SEKTOR];
        if let Err(h) = a.oku(bas, &mut p) {
            return h;
        }
        if bpb_oku(bb, &p, bas, boy).is_ok() {
            return 0;
        }
    }
    GC
}
unsafe fn yol_al<'a>(p: *const u8, n: u64) -> &'a [u8] {
    if n == 0 {
        &[]
    } else {
        core::slice::from_raw_parts(p, n as usize)
    }
}
fn kod(r: Sonuc<()>) -> i32 {
    match r {
        Ok(()) => 0,
        Err(h) => h,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_bul(b: *mut Birim, yol: *const u8, n: u64, g: *mut Girdi) -> i32 {
    match (*b).bul(yol_al(yol, n)) {
        Ok(v) => {
            *g = v;
            0
        }
        Err(h) => h,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_dizin_oku(b: *mut Birim, yol: *const u8, n: u64, sira: u64, g: *mut Girdi) -> i32 {
    match (*b).dizin_oku(yol_al(yol, n), sira) {
        Ok(Some(v)) => {
            *g = v;
            1
        }
        Ok(None) => 0,
        Err(h) => h,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_olustur(b: *mut Birim, yol: *const u8, n: u64, dizin: bool, g: *mut Girdi) -> i32 {
    match (*b).olustur(yol_al(yol, n), dizin) {
        Ok(v) => {
            *g = v;
            0
        }
        Err(h) => h,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_sil(b: *mut Birim, yol: *const u8, n: u64) -> i32 {
    kod((*b).sil(yol_al(yol, n)))
}
#[no_mangle]
pub unsafe extern "C" fn fat32_adlandir(b: *mut Birim, yol: *const u8, n: u64, ad: *const u8, ad_n: u64) -> i32 {
    kod((*b).adlandir(yol_al(yol, n), yol_al(ad, ad_n)))
}
#[no_mangle]
pub unsafe extern "C" fn fat32_tasi(b: *mut Birim, yol: *const u8, n: u64, hedef: *const u8, hedef_n: u64) -> i32 {
    kod((*b).tasi(yol_al(yol, n), yol_al(hedef, hedef_n)))
}
#[no_mangle]
pub unsafe extern "C" fn fat32_oku(b: *mut Birim, g: *mut Girdi, konum: u64, hedef: *mut u8, n: u64) -> i64 {
    if n == 0 {
        return 0;
    }
    match (*b).oku(&mut *g, konum, core::slice::from_raw_parts_mut(hedef, n as usize)) {
        Ok(v) => v as i64,
        Err(h) => h as i64,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_ekle(b: *mut Birim, g: *mut Girdi, kaynak: *const u8, n: u64) -> i64 {
    if n == 0 {
        return 0;
    }
    match (*b).ekle(&mut *g, core::slice::from_raw_parts(kaynak, n as usize)) {
        Ok(v) => v as i64,
        Err(h) => h as i64,
    }
}
#[no_mangle]
pub unsafe extern "C" fn fat32_kirp(b: *mut Birim, g: *mut Girdi) -> i32 {
    kod((*b).kirp(&mut *g))
}
#[no_mangle]
pub unsafe extern "C" fn fat32_bicimle(a: *const Aygit, sek_kume: u32) -> i32 {
    kod(bicimle(&*a, sek_kume))
}
fn bicimle(a: &Aygit, sek_kume: u32) -> Sonuc<()> {
    if a.salt {
        return Err(IZIN);
    }
    if sek_kume == 0 || !sek_kume.is_power_of_two() || sek_kume > 128 || a.sektor > u32::MAX as u64 {
        return Err(DEGER);
    }
    const AYRILMIS: u64 = 32;
    let toplam = a.sektor;
    if toplam <= AYRILMIS {
        return Err(YER);
    }
    let mut fat_boy = 1u64;
    let mut kumeler;
    loop {
        if AYRILMIS + 2 * fat_boy >= toplam {
            return Err(YER);
        }
        kumeler = (toplam - AYRILMIS - 2 * fat_boy) / sek_kume as u64;
        let gereken = (kumeler + 2).div_ceil(128);
        if gereken <= fat_boy {
            break;
        }
        fat_boy = gereken;
    }
    if kumeler < KUME_ALT as u64 || kumeler > KUME_TAVAN as u64 {
        return Err(YER);
    }
    let sifir = [0u8; SEKTOR];
    let veri = AYRILMIS + 2 * fat_boy;
    for lba in 0..veri + sek_kume as u64 {
        a.yaz(lba, &sifir)?;
    }
    let mut s = [0u8; SEKTOR];
    s[0..3].copy_from_slice(&[0xEB, 0x58, 0x90]);
    s[3..11].copy_from_slice(b"RAIDENOS");
    yaz16(&mut s, 11, SEKTOR as u16);
    s[13] = sek_kume as u8;
    yaz16(&mut s, 14, AYRILMIS as u16);
    s[16] = 2;
    s[21] = 0xF8;
    yaz32(&mut s, 32, toplam as u32);
    yaz32(&mut s, 36, fat_boy as u32);
    yaz32(&mut s, 44, 2);
    yaz16(&mut s, 48, 1);
    yaz16(&mut s, 50, 6);
    s[66] = 0x29;
    s[71..82].copy_from_slice(b"RAIDENDISK ");
    s[82..90].copy_from_slice(b"FAT32   ");
    s[510] = 0x55;
    s[511] = 0xAA;
    a.yaz(0, &s)?;
    a.yaz(6, &s)?;
    let mut f = [0u8; SEKTOR];
    yaz32(&mut f, 0, 0x4161_5252);
    yaz32(&mut f, 484, 0x6141_7272);
    yaz32(&mut f, 488, 0xFFFF_FFFF);
    yaz32(&mut f, 492, 0xFFFF_FFFF);
    f[510] = 0x55;
    f[511] = 0xAA;
    a.yaz(1, &f)?;
    a.yaz(7, &f)?;
    let mut t = [0u8; SEKTOR];
    yaz32(&mut t, 0, 0x0FFF_FFF8);
    yaz32(&mut t, 4, ZINCIR_SON);
    yaz32(&mut t, 8, ZINCIR_SON);
    a.yaz(AYRILMIS, &t)?;
    a.yaz(AYRILMIS + fat_boy, &t)
}

#[cfg(not(test))]
extern "C" {
    fn fat32_panik(ileti: *const u8, boy: usize) -> !;
    fn fat32_simdi() -> u32;
}
fn simdi() -> u32 {
    unsafe { fat32_simdi() }
}

#[cfg(not(test))]
#[panic_handler]
fn panik(_: &core::panic::PanicInfo) -> ! {
    let m = "fat32: rust panigi";
    unsafe { fat32_panik(m.as_ptr(), m.len()) }
}
