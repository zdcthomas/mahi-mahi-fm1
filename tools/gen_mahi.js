// Writes firmware/src/rt_tables.h: node tools/gen_mahi.js
const fs = require("fs"), path = require("path"), R = require("../tests/mahi/load.js");
const SR = 44100, rows = (a, n) => a.map((x, i) => (i % n ? "" : "\n    ") + x + ",").join(" ").replace(/ \n/g, "\n");
const SIN = [], INC = [], SEMI = [];
for (let i = 0; i < 4096; i++) SIN.push(Math.round(Math.sin(i * 2 * Math.PI / 4096) * 32767));
for (let m = 0; m < 128; m++) INC.push(Math.round(440 * 2 ** ((m - 69) / 12) * 4294967296 / SR) + "u");
for (let i = 0; i < 60 * 64 + 1; i++) SEMI.push(Math.round(65536 * 2 ** ((i - 768) / 64 / 12)));
let s = `/* SPDX-License-Identifier: GPL-3.0-only */\n/* Made by tools/gen_mahi.js from the prototype. Do not edit. */\n#pragma once\n#include <stdint.h>\n`;
s += `static const int16_t RT_SIN[4096] = {${rows(SIN, 16)}\n};\nstatic const uint32_t RT_NOTE_INC[128] = {${rows(INC, 8)}\n};\n/* pitch factor Q16 per 1/64 semitone, -12 .. +48 semitones */\n#define RT_SEMI_LO (-768)\n#define RT_SEMI_N 3841\nstatic const int32_t RT_SEMI[RT_SEMI_N] = {${rows(SEMI, 12)}\n};\n`;
s += `static const uint32_t RT_LFO_INC[4] = {${[4, 5, 6, 7].map((r) => Math.floor(r * 4294967296 * 32 / SR) + "u").join(", ")}};   /* 4..7 Hz, per block of 32 */\n`;
s += "enum {   /* where a trait switches a feature on */\n" + Object.entries(R.TH).map(([k, v]) => `    TH_${k.replace(/[A-Z]/g, (c) => "_" + c).toUpperCase()} = ${v},`).join("\n") + "\n};\n";
fs.writeFileSync(path.join(__dirname, "../firmware/src/rt_tables.h"), s);
