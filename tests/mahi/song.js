// Random play on six tracks: writes the actions (ops file) and what the prototype makes of them. song.c plays the same.
const fs = require("fs"), R = require("./load.js");
const seed0 = +process.argv[2], N = +process.argv[3], opsFile = process.argv[4];
let s = (seed0 * 2654435761 + 1) >>> 0; const rnd = (n) => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return (s >>> 7) % n; };
const ops = [], out = [], op = (...a) => ops.push(a.join(" "));
let H = 0; const h = (x) => { for (const k of [0, 8, 16, 24]) H = Math.imul(H ^ ((x >>> k) & 255), 16777619) >>> 0; };
const E = R.engine(16), S = R.song(), who = Array(6).fill(null), down = [];
const lev = (v, tr) => Math.floor((v + 28) * tr.level / 100) - 28;
function render(blocks) { const b = new Int32Array(32 * blocks); R.songRun(E, S, b, b.length); H = 2166136261; b.forEach(h); out.push(`r ${S.tick} ${H.toString(16).padStart(8, "0")}`); }
function dump(i) { const t = S.tracks[i]; H = 2166136261; t.events.forEach((e) => { h(e.t); h(e.len); h(e.note); h(e.vel); h(e.part); }); out.push(`t ${i} ${t.events.length} ${t.bars} ${t.shape} ${H.toString(16).padStart(8, "0")}`); }
function up(j) { const d = down.splice(j, 1)[0]; op("u", j); R.songUp(S, d.h); for (const m of d.notes) R.noteOff(E, d.owner, m); }
function cast(i, sd) { op("c", i, sd); const c = R.creature(R.wild(sd), sd); who[i] = c; if (S.on) S.tracks[i].next = { c }; else R.songCast(E, S.tracks[i], c); }
let nextSeed = seed0 * 100000; const drums = [], tunes = [];
for (let k = nextSeed; drums.length < 60 || tunes.length < 60; k++) { const g = R.wild(k), v = R.voice(g); (R.type(v, R.traits(v)) === "Drum" ? drums : tunes).push(k); }
for (let i = 0; i < 6; i++) cast(i, i === 0 ? drums.pop() : tunes.pop());
for (let n = 0; n < N; n++) {
  const i = rnd(6), tr = S.tracks[i], k = rnd(100), L = tr.bars * 16, c = tr.who;
  if (k < 30) { const b = 1 + rnd(120); op("r", b); render(b); }
  else if (k < 45 && c && down.length < 6) {
    const key = 41 + rnd(40), vel = 40 + rnd(80), part = c.beat ? rnd(4) : -1; op("d", i, key, part, vel);
    if (part >= 0) { const g = R.songDown(S, tr, null, part, vel); R.hitPart(E, tr.owner, tr.kit, Math.min(part, 2), lev(vel, tr), part === 3); down.push({ h: g, notes: [], owner: tr.owner }); }
    else { const notes = R.chord(key, tr.shape, S.scale), g = R.songDown(S, tr, notes, -1, vel); for (const m of notes) R.noteOn(E, tr.owner + "L", tr.voice, m, lev(vel, tr)); down.push({ h: g, notes, owner: tr.owner + "L" }); }
  }
  else if (k < 60 && down.length) up(rnd(down.length));
  else if (k < 63) { op("p"); if (S.on) { while (down.length) up(0); R.songStop(E, S); } else { S.rec = false; if (S.armed) { S.armed = false; S.rec = true; S.pass++; } R.songStart(S); } }
  else if (k < 66) { op("e"); if (S.rec) S.rec = false; else if (S.armed) S.armed = false; else if (S.on) { S.rec = true; S.pass++; } else S.armed = true; }
  else if (k < 69) { while (down.length) up(0); const b = [1, 2, 4][rnd(3)]; op("b", i, b); if (S.tracks[i].events.length < 60) R.songBars(tr, b); }
  else if (k < 72) { while (down.length) up(0); op("z", i); R.songUndo(tr); }
  else if (k < 78 && c) { while (down.length) up(0); const at = rnd(L), part = rnd(4), note = 40 + rnd(40); op("s", i, at, part, note);
    if (tr.kit) R.stepHit(S, tr, at, part, 100); else { R.songMark(tr); R.stepNotes(S, tr, at, R.chord(note, tr.shape, S.scale), 100, 24 * (1 + rnd(5))); ops[ops.length - 1] += " " + tr.events[tr.events.length - 1].len; } }
  else if (k < 82) { while (down.length) up(0); const drum = rnd(4) === 0, list = drum ? drums : tunes; if (list.length) cast(i, list.pop()); }
  else if (k < 88) { const lv = rnd(25) * 5, sh = rnd(tr.kit ? 4 : 5), sc = rnd(11), bpm = 50 + rnd(150), mu = rnd(8) === 0; op("k", i, lv, sh, sc, bpm, +mu); tr.level = lv; tr.shape = sh; S.scale = sc; S.bpm = bpm; tr.mute = mu; if (mu) R.allOff(E, tr.owner); }
  else if (k < 92 && who.some(Boolean)) { const sd = rnd(1 << 30); op("v", i, sd); const r = R.visitor(tr, S.tracks.map((t) => t.who), i, sd); if (r) { const v = R.voice(r.dna), t = R.traits(v); H = 2166136261; r.dna.forEach(h); out.push(`v ${r.how} ${R.name(r.dna, t).toUpperCase()} ${H.toString(16).padStart(8, "0")}`); } else out.push("v none"); }
  else { op("t", i); dump(i); }
  for (const t of S.tracks) while (t.past.length > 4) t.past.shift();
}
op("r", 400); render(400); for (let i = 0; i < 6; i++) { op("t", i); dump(i); }
out.push(`steals ${E.steals}`);
fs.writeFileSync(opsFile, ops.join("\n") + "\n"); process.stdout.write(out.join("\n") + "\n");
