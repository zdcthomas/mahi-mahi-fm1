const R = require("./load.js"); let H = 0;
const h = (x) => { for (const k of [0, 8, 16, 24]) H = Math.imul(H ^ ((x >>> k) & 255), 16777619) >>> 0; };
const V = ["algo", "ratioA", "ratioB", "ratioC", "depthB", "depthC", "feedback", "attackMs", "decayMs", "sustain", "releaseMs", "brightMs", "noise", "drop", "vibrato", "octave", "kAtk", "kDec", "kRel", "kBright", "brightSus", "kNoise", "kDrop", "vib64", "lfoInc"];
const hv = (v) => V.forEach((k) => h(v[k])), out = (p, f) => { H = 2166136261; f(); return p + H.toString(16).padStart(8, "0"); };
let dna = new Uint8Array(96), o = "";
for (let s = +process.argv[2]; s < +process.argv[3]; s++) {
  const prev = dna; dna = R.wild(s);
  if (s % 3 === 1) dna = R.withShown(dna, R.mutate(dna.subarray(0, 24), 5, 80, (s * 77) >>> 0, 24));
  if (s % 3 === 2) dna = R.inherit(prev, dna, 4, (s * 31) >>> 0).dna;
  const c = R.creature(dna, s);
  const w = [s, c.name.toUpperCase(), c.type.toUpperCase(), ...R.TRAITS.map((k) => c.traits[k]), out("v", () => hv(c.voice)), out("d", () => dna.forEach(h)),
    out("p", () => c.palette.forEach(([r, g, b]) => h((r >> 3) << 11 | (g >> 2) << 5 | b >> 3))), ...c.frames.map((f) => out("f", () => f.forEach(h)))];
  if (c.beat) w.push(out("k", () => c.kit.forEach((k) => { hv(k.v); h(k.note); })), out("b", () => { c.beat.parts.forEach((p) => p.forEach(h)); h(c.beat.swing); h(c.beat.open); }));
  o += w.join(" ") + "\n";
}
process.stdout.write(o);
