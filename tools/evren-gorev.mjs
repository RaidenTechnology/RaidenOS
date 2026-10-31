#!/usr/bin/env node
// EVREN yan görevi: bir istek dosyasını bir role sorar, cevabı akışla
// terminale basar ve <istek>.cevap.md olarak kaydeder. Etkileşimsiz; asıl
// geliştirme sürerken arkada bir Terminal sekmesinde çalışsın diye.
//
//   node tools/evren-gorev.mjs <rol> <istek.md> [ek dosya ...]
//
// Ek dosyalar isteğin sonuna kod bloğu olarak eklenir. Dikkat: istek ve
// ekler EVREN API'sine (dış sunucu) gider; gizli bir şey ekleme.
// Anahtar: EVREN_LLM_KEY ortam değişkeni ya da (Windows) kayıt defteri.
import { readFileSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { basename, extname } from "node:path";

const API = "https://evren-llmapi.ssyz.org.tr/v1/chat/completions";

// evren-terminal/roller.json'daki rollerle aynı modeller; sistem metinleri
// RaidenOS bağlamına göre.
const ROLLER = {
  kod: {
    model: "deepseek-v4.1-flash",
    sistem: "Sen deneyimli bir işletim sistemi ve sistem programlama mühendisisin. x86-64, freestanding C++20, GNU assembly, UEFI ve ACPI konularında uzmansın. RaidenOS adlı hobi çekirdeğine yardım ediyorsun: QEMU q35'te çalışır, clang ile derlenir, istisna ve RTTI yok, kod ve yorumlar Türkçe adlandırılır. Emin olmadığın yerde bunu açıkça söyle, uydurma. Spesifikasyondan bir değer verirken hangi belge ve bölüm olduğunu yaz. Türkçe cevap ver.",
  },
  donanim: {
    model: "glm-5.3",
    sistem: "Sen bir donanım ve gömülü sistem mühendisisin. ESP32-S3, seri haberleşme (UART), güç tasarımı ve PCB konusunda adım adım düşünürsün. Sayı verirken kaynağını ya da varsayımını söyle. Türkçe cevap ver.",
  },
  icerik: {
    model: "qwen3.8-flash-next",
    sistem: "Sen Türkçe teknik içerik yazarısın. Ortaokul öğrencilerine sunum, Instagram açıklaması ve blog yazısı hazırlarsın. Sade, akıcı ve doğru Türkçe kullan; teknik terimleri gerektiğinde basitçe açıkla.",
  },
  gorsel: {
    model: "mimo-v2.6-pro",
    sistem: "Sen bir görsel analiz uzmanısın. Ekran görüntüsü, devre şeması ve PCB görsellerini inceler; ne gördüğünü, olası hataları ve iyileştirmeleri maddeler hâlinde anlatırsın. Türkçe cevap ver.",
  },
};

const [rolAdi, istekYolu, ...ekler] = process.argv.slice(2);
const rol = ROLLER[rolAdi];
if (!rol || !istekYolu) {
  console.error(`Kullanım: node tools/evren-gorev.mjs <${Object.keys(ROLLER).join("|")}> <istek.md> [ek ...]`);
  process.exit(1);
}

function anahtarBul() {
  if (process.env.EVREN_LLM_KEY) return process.env.EVREN_LLM_KEY;
  if (process.platform === "win32") {
    try {
      const cikti = execFileSync("reg", ["query", "HKCU\\Environment", "/v", "EVREN_LLM_KEY"], { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] });
      const m = cikti.match(/EVREN_LLM_KEY\s+REG_\w+\s+(\S+)/);
      if (m) return m[1];
    } catch {}
  }
  return null;
}

const ANAHTAR = anahtarBul();
if (!ANAHTAR) {
  console.error("EVREN_LLM_KEY bulunamadi.");
  process.exit(1);
}

let istek = readFileSync(istekYolu, "utf8");
for (const ek of ekler) {
  const dil = { ".cpp": "cpp", ".hpp": "cpp", ".S": "asm", ".c": "c", ".h": "c" }[extname(ek)] ?? "";
  istek += `\n\n### ${ek}\n\`\`\`${dil}\n${readFileSync(ek, "utf8")}\n\`\`\`\n`;
}

const gri = (s) => `\x1b[90m${s}\x1b[0m`;
const mavi = (s) => `\x1b[36m${s}\x1b[0m`;
process.stdout.write(`\x1b]0;EVREN ${rolAdi}: ${basename(istekYolu)}\x07`);
console.log(mavi(`EVREN · ${rolAdi} · ${rol.model}`) + gri(` · ${istekYolu} · ${ekler.length} ek · ${istek.length} karakter`));

const baslangic = Date.now();
const yanit = await fetch(API, {
  method: "POST",
  headers: { "Content-Type": "application/json", "X-API-Key": ANAHTAR },
  body: JSON.stringify({
    model: rol.model,
    messages: [{ role: "system", content: rol.sistem }, { role: "user", content: istek }],
    stream: true,
  }),
});
if (!yanit.ok) {
  console.error(`HTTP ${yanit.status}: ${(await yanit.text()).slice(0, 300)}`);
  process.exit(1);
}

// Server-Sent Events: her satır "data: {...}", sonda "data: [DONE]".
const cozucu = new TextDecoder();
let tampon = "", cevap = "", dusunuyor = false, bitis = "(yok)";
for await (const parca of yanit.body) {
  tampon += cozucu.decode(parca, { stream: true });
  const satirlar = tampon.split("\n");
  tampon = satirlar.pop();
  for (const satir of satirlar) {
    if (!satir.startsWith("data:")) continue;
    const veri = satir.slice(5).trim();
    if (veri === "[DONE]") continue;
    let secim;
    try { secim = JSON.parse(veri).choices?.[0]; } catch { continue; }
    // "length" = cevap uzunluk sınırında kesildi; sessizce tamam sanılmasın.
    if (secim?.finish_reason) bitis = secim.finish_reason;
    const delta = secim?.delta;
    if (!delta) continue;
    const dusunce = delta.reasoning_content ?? delta.reasoning;
    if (dusunce) {
      if (!dusunuyor) { process.stdout.write(gri("[düşünüyor] ")); dusunuyor = true; }
      process.stdout.write(gri(dusunce));
    }
    if (delta.content) {
      if (dusunuyor) { process.stdout.write("\n\n"); dusunuyor = false; }
      cevap += delta.content;
      process.stdout.write(delta.content);
    }
  }
}

const cikti = istekYolu.replace(/\.md$/, "") + ".cevap.md";
const kesik = bitis !== "stop";
writeFileSync(cikti, `<!-- EVREN ${rolAdi} · ${rol.model} · ${((Date.now() - baslangic) / 1000).toFixed(0)} sn · bitis: ${bitis}${kesik ? " · CEVAP EKSIK OLABILIR" : ""} -->\n\n${cevap}\n`);
console.log("\n" + mavi(`Kaydedildi: ${cikti}`) + (kesik ? `\x1b[31m  (bitis: ${bitis}, cevap eksik olabilir)\x1b[0m` : ""));
// Akışın soketi kapanırken process.exit'e yetişmesin diye kendiliğinden bitmeyi bekle.
