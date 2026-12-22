// SPDX-License-Identifier: MPL-2.0
// FROST-1 im Browser-Emulator, in Node: Start, 40 s Klang, Bildschirm, Stilwechsel, Tasten halten, Effekt, Speichern.
// node tests/host/emu_test.mjs app/build/emu/app.wasm [OUT_DIR]
import fs from "node:fs";
const wasm = fs.readFileSync(process.argv[2] || "app/build/emu/app.wasm");
const outDir = process.argv[3];
let fails = 0;
const check = (c, m) => { if (!c) { console.log("FAIL " + m); fails++; } };
const env = new Proxy({}, { get: () => () => 0 });
const { instance } = await WebAssembly.instantiate(wasm, { env, wasi_snapshot_preview1: env });
const ex = instance.exports, mem = ex.memory;
ex.web_master(2800);
ex.web_boot();
let peak = 0, sum = 0, n = 0, bad = 0;
function run(secs) {
  for (let i = 0; i < secs * 44100 / 128; i++) {
    ex.web_render(128);
    const l = new Float32Array(mem.buffer, ex.web_out_l(), 128), r = new Float32Array(mem.buffer, ex.web_out_r(), 128);
    for (let k = 0; k < 128; k++) {
      const a = Math.abs(l[k]), b = Math.abs(r[k]);
      if (!(a <= 1) || !(b <= 1)) bad++;
      peak = Math.max(peak, a, b); sum += l[k] * l[k] + r[k] * r[k]; n += 2;
    }
  }
}
function shot(name) {
  if (!outDir) return;
  const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240);
  const px = Buffer.alloc(240 * 240 * 3);
  for (let i = 0; i < 240 * 240; i++) {
    const c = ((fb[i] & 255) << 8) | (fb[i] >> 8);
    px[3 * i] = (c >> 11) << 3; px[3 * i + 1] = ((c >> 5) & 63) << 2; px[3 * i + 2] = (c & 31) << 3;
  }
  fs.writeFileSync(`${outDir}/${name}.ppm`, Buffer.concat([Buffer.from("P6 240 240 255\n"), px]));
}
const tap = (b) => { ex.web_buttons(1 << b); run(0.1); ex.web_buttons(0); run(0.1); };
const t0 = Date.now();
run(1.5);
shot("emu_splash");
tap(6); run(0.6);                               // HOME: den Splash wegtippen
tap(10);                                        // PLAY: nach dem Einschalten spielt nichts von selbst
run(40);
const ms = Date.now() - t0;
console.log(`  40 s: peak ${peak.toFixed(3)}, rms ${Math.sqrt(sum / n).toFixed(4)}, blits ${ex.web_blits()}, ${ms} ms`);
check(bad === 0, `NaN oder ueber Vollaussteuerung: ${bad}`);
check(peak > 0.1 && peak < 1, `peak ${peak}`);
check(ex.web_blits() > 100, "der Bildschirm wurde gezeichnet");
shot("emu_song");
ex.web_enc(2, 1); run(5);                       // PRESETS: der naechste Stil (vorgemerkt, Wechsel auf der Eins)
shot("emu_style");
ex.web_buttons(1 << 8); run(0.1); ex.web_buttons(0); run(0.3);   // ARP: Spielen
ex.web_keys(1 << 11); run(2); ex.web_keys(0); run(1);           // E4 halten
shot("emu_play");
tap(0); run(0.3);                               // FX
const fbsum = () => { const f = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240); let h = 0; for (let i = 240 * 145; i < 240 * 168; i++) h += f[i] !== 0; return h; };
const fx0 = fbsum();
ex.web_keys(1 << 17); run(1.5);                 // A#4 halten: Monk choir (bis 0.9.2 stand hier eine freie Taste)
check(fbsum() !== fx0, "der Effekt steht mit Namen auf der Seite");
shot("emu_fx");
ex.web_keys(0); run(1);
tap(7); run(0.5);                               // SAVE
check(ex.web_store_writes() > 0, "gespeichert");
console.log(fails ? `emu: ${fails} FAILED` : "emu: ok");
process.exit(fails ? 1 : 0);
