// Plays four public-domain classics with synthesized instruments (16 kHz mono).
//   node classics.cjs 0..3   render one piece to a WAV and pack/classic<n>.raw
//   node classics.cjs pack   compress all four (IMA ADPCM) into ../pack/classics.bin
const fs = require('fs'), path = require('path');
const SR = 16000, TAU = Math.PI * 2, out = n => path.join(__dirname, '../pack/classic' + n + '.raw');
const names = ['Fur-Elise-Beethoven', 'Blue-Danube-Strauss', 'Rondo-alla-Turca-Mozart', 'Ode-to-Joy-Beethoven'];
let seed = 11;
const rnd = () => (seed = (seed * 1664525 + 1013904223) >>> 0) / 2 ** 32 * 2 - 1;
const hz = m => 440 * 2 ** ((m - 69) / 12);
const pitch = s => { const m = /^([A-G])(#?)(\d)$/.exec(s); if (!m) throw Error('note ' + s); return 12 * (+m[3] + 1) + { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 }[m[1]] + (m[2] ? 1 : 0); };

// "E5:3 [C4 E4]:2 r | ..." -> notes. Every full bar must add up, so a missing note is an error. ~ ties to the note before.
function score(text, bar, start = 0) {
  const notes = []; let t = start;
  text.split('|').forEach((b, i, all) => {
    const t0 = t;
    for (const [, tie, ch, one, d] of b.matchAll(/(~?)(?:\[([^\]]+)\]|([A-Gr]#?\d?))(?::(\d+))?/g)) {
      const len = +(d || 1), ps = (ch || one).trim().split(/\s+/);
      if (tie) notes.filter(n => n.t + n.len === t).forEach(n => n.len += len);
      else if (ps[0] !== 'r') ps.forEach((p, j) => notes.push({ t, len, m: pitch(p), j, of: ps.length }));
      t += len;
    }
    if (i && i < all.length - 1 && t - t0 !== bar) throw Error(`bar ${i} has ${t - t0} of ${bar}: ${b}`);
  });
  return { notes, end: t };
}
let buf;
function add(at, sec, f) { const s = Math.round(at * SR), n = Math.min(Math.round(sec * SR), buf.length - s); for (let i = 0; i < n; i++) buf[s + i] += f(i / SR, i); }
// Sum of sines with a decay each, made with rotating phasors (fast).
function partials(at, sec, list, env) {
  const ps = list.filter(p => p[0] < 7300).map(([f, a, d, ph = 0]) => ({ c: Math.cos(TAU * f / SR), s: Math.sin(TAU * f / SR), x: a * Math.cos(ph), y: a * Math.sin(ph), k: Math.exp(-d / SR) }));
  add(at, sec, t => { let v = 0; for (const p of ps) { v += p.y; const x = (p.x * p.c - p.y * p.s) * p.k; p.y = (p.x * p.s + p.y * p.c) * p.k; p.x = x; } return v * env(t); });
}
function piano(at, m, len, vel) {
  const f = hz(m), list = [], bright = 1.75 - .75 * vel, base = .5 + f / 420;
  for (let k = 1; k <= 16; k++) {
    const fk = f * k * Math.sqrt(1 + .00035 * k * k), a = vel * .2 * Math.abs(Math.sin(Math.PI * k / 7.6)) / .4 / k ** bright, d = base * (1 + .22 * k);
    list.push([fk * .99965, a * .62, d * 1.7], [fk * 1.00035, a * .38, d * .4, .5]);   // quick first decay, long after-sound
  }
  const rel = .16; partials(at, len + rel, list, t => Math.min(1, t / .002) * (t < len ? 1 : ((len + rel - t) / rel) ** 2));
  let lp = 0; add(at, .03, t => (lp += .3 * (rnd() - lp)) * vel * .05 * (1 - t / .03));   // hammer
}
function celesta(at, m, vel, len = 1.4) { const f = hz(m); partials(at, len, [[f, vel * .16, 3], [f * 2, vel * .02, 5], [f * 4.02, vel * .05, 8], [f * 6.9, vel * .012, 16]], t => Math.min(1, t / .002) * Math.min(1, (len - t) / .1)); }
function bowed(at, m, len, vel, { att = .07, rel = .16, soft = 1.25, voices = 4, vib = .0035 } = {}) {
  const f = hz(m), tot = len + rel, K = Math.min(18, Math.floor(7000 / f));
  for (let v = 0; v < voices; v++) {
    const d = 1 + (v - (voices - 1) / 2) * .0021, rate = 5.1 + .35 * v, p0 = rnd() * 3, amps = [];
    for (let k = 1; k <= K; k++) amps.push(vel * .15 / voices / k ** soft * (1 + .5 * Math.exp(-(((f * k - 1100) / 500) ** 2))));
    let ph = p0; const own = att * (1 + .15 * rnd());
    add(at, tot, t => { ph += TAU * f * d * (1 + vib * Math.sin(TAU * rate * t + p0) * Math.min(1, t * 3)) / SR; const e = Math.min(1, t / own) * Math.min(1, (tot - t) / rel); const s = Math.sin(ph), c2 = 2 * Math.cos(ph); let a = 0, b = s, sum = 0; for (let k = 0; k < K; k++) { sum += amps[k] * b; const n = c2 * b - a; a = b; b = n; } return sum * e * (.85 + .15 * Math.cos(Math.PI * Math.min(1, t / tot))); });
  }
}
function horn(at, m, len, vel) {
  const f = hz(m), rel = .12, tot = len + rel; let ph = 0;
  add(at, tot, t => { ph += TAU * f * (1 + .0018 * Math.sin(TAU * 4.8 * t)) / SR; const e = Math.min(1, t / .045) * Math.min(1, (tot - t) / rel), b = .45 + .25 * e * vel; let a = 1, s = 0; for (let k = 1; k <= 12 && f * k < 6500; k++) { s += a * Math.sin(k * ph); a *= b; } return s * e * vel * .15; });
}
function pizz(at, m, vel) { const f = hz(m), l = []; for (let k = 1; k <= 10; k++) l.push([f * k, vel * .28 / k ** 1.3 * Math.abs(Math.sin(k * .9)), 5 + f / 200 + k * 1.8]); partials(at, .7, l, t => Math.min(1, t / .003) * Math.min(1, (.7 - t) / .1)); }
function drum(at, g, f0 = 130) { let ph = 0, lp = 0; add(at, .5, t => { ph += TAU * (f0 + 60 * Math.exp(-t * 30)) / SR; lp += .25 * (rnd() - lp); return g * ((Math.sin(ph) + .4 * Math.sin(1.5 * ph) + .25 * Math.sin(2.1 * ph)) * Math.exp(-t * 9) + lp * .5 * Math.exp(-t * 50)); }); }
function triangle(at, g) { partials(at, .5, [[4170, g, 9], [5630, g * .7, 11], [6890, g * .5, 14]], t => Math.min(1, t / .001) * Math.min(1, (.5 - t) / .1)); }
function chord(at, ps, len, f) { ps.forEach(p => f(at, pitch(p), len)); }

// A small hall: eight damped echoes and three smearing filters.
function finish(wet, rms, end) {
  const N = buf.length, combs = [809, 863, 927, 983, 1031, 1081, 1129, 1171].map(n => ({ d: new Float64Array(n), p: 0, l: 0 })), alls = [201, 160, 123].map(n => ({ d: new Float64Array(n), p: 0 }));
  const res = new Float64Array(N); let x1 = 0, y1 = 0; const k = Math.exp(-TAU * 95 / SR);
  for (let i = 0; i < N; i++) {
    let s = 0; for (const c of combs) { const v = c.d[c.p]; c.l += .6 * (v - c.l); c.d[c.p] = buf[i] + .83 * c.l; c.p = (c.p + 1) % c.d.length; s += v; }
    for (const a of alls) { const v = a.d[a.p], o = v - .5 * s; a.d[a.p] = s + .5 * o; a.p = (a.p + 1) % a.d.length; s = o; }
    const m = buf[i] + wet * s / 8; y1 = k * (y1 + m - x1); x1 = m; res[i] = y1;   // the small speaker has no deep bass
  }
  const have = Math.sqrt(res.reduce((a, v) => a + v * v, 0) / N), g = rms / have, tail = Math.round(1.2 * SR);
  return Int16Array.from(res, (v, i) => Math.round(30000 * Math.tanh(v * g) * Math.min(1, i / 80, (N - 1 - i) / tail)));
}
// beats -> seconds, with a slowing at the end
const clock = (unit, end, slow, r) => b => .15 + b * unit + (b > end - slow ? r * unit * (b - end + slow) ** 2 / slow : 0);
const hum = () => rnd() * .004;

const pieces = [
  () => { // Fur Elise, WoO 59: opening section, middle phrase and return
    const run = 'E5 D#5 E5 B4 D5 C5 | A4:2 r C4 E4 A4 | B4:2 r E4 ', A = run + 'G#4 B4 | C5:2 r E4 E5 D#5 | ' + run + 'C5 B4 | ';
    const B = 'E5:3 G4 F5 E5 | D5:3 F4 E5 D5 | C5:3 E4 D5 C5 | B4:2 r E4 E5 r | r E5 E6 r r D#5 | E5 r r D#5 E5 D#5 | ';
    const R = score('E5 D#5 | ' + A + 'A4:4 E5 D#5 | ' + A + 'A4:2 r B4 C5 D5 | ' + B + A + 'A4:2 r B4 C5 D5 | ' + B + A + 'A4:6 |', 6);
    const a = 'A2 E3 A3 r:3 | ', e = 'E2 E3 G#3 r:3 | ', LA = 'r:6 | ' + a + e + a + 'r:6 | ' + a + e + a;
    const LB = 'C3 G3 C4 r:3 | G2 G3 B3 r:3 | ' + a + 'E2 E3 E4 r r E4 | E5 r r D#5 E5 r | r D#5 E5 r:3 | ';
    const L = score('r:2 | ' + LA + LA + LB + LA + LB + LA, 6);
    if (R.end !== L.end) throw Error('hands differ ' + R.end + ' ' + L.end);
    const T = clock(.198, R.end, 10, .12); buf = new Float64Array(Math.round((T(R.end) + 2.6) * SR));
    const swell = t => { const p = ((t - 2) % 48 + 48) % 48; return .5 + .16 * Math.sin(Math.PI * p / 48) + (t > 98 && t < 122 || t > 182 && t < 206 ? .14 : 0); };
    R.notes.forEach(n => { const v = swell(n.t) * (1 + .06 * rnd()), t = T(n.t) + hum(); piano(t, n.m, (T(n.t + n.len) - T(n.t)) * (n.len > 1 ? 1.5 : 1.25), v); if (n.t >= 182) celesta(t, n.m + 12, v * .42); });
    L.notes.forEach(n => piano(T(n.t) + hum(), n.m, n.m >= 64 ? .3 : T((Math.floor((n.t - 2) / 6) + 1) * 6 + 1) - T(n.t), swell(n.t) * .74));
    return finish(.55, .15);
  },
  () => { // The Blue Danube, Op. 314: first waltz
    const ans = (x, y) => [x, y];
    const tune = (last) => 'D4 F#4 A4 | A4:3 | r:3 | r:2 D4 | D4 F#4 A4 | A4:3 | r:3 | r:2 C#4 | C#4 E4 B4 | B4:3 | r:3 | r:2 C#4 | C#4 E4 B4 | B4:3 | r:3 | r:2 D4 | D4 F#4 A4 | D5:3 | r:3 | r:2 D4 | D4 F#4 A4 | D5:3 | r:3 | r:2 E4 | E4 G4 B4 | B4:3 | ~B4 G#4 A4 | F#5:3 | ~F#5 D5 F#4 | F#4:2 E4 | B4:2 A4 | ' + last;
    const reply = [['F#5 A5', 'D5 F#5'], ['F#5 A5', 'E5 G5'], ['G5 B5', 'E5 G5'], ['G5 B5', 'D5 F#5'], ['A5 D6', 'F#5 A5'], ['B5 D6', 'G5 B5']].map(([x, y]) => `r:3 | r:2 [${x}] | [${x}] r [${y}] | [${y}] r:2 | `).join('') + 'r:3 | '.repeat(8);
    const M = score('r:5 D4 | ' + tune('D4:2 D4 | ') + tune('D4:3 |'), 3), Q = score('r:6 | ' + reply + reply, 3);
    const c = { D: ['D3', 'A3 D4 F#4'], A: ['A2', 'G3 C#4 E4'], E7: ['E3', 'G#3 B3 D4'], G: ['G2', 'G3 B3 D4'], e: ['E3', 'G3 B3 E4'], Da: ['A2', 'A3 D4 F#4'] };
    const h = [...'DDDDDDAAAAAAAADDDDDDDDGGee', 'E7', 'Da', 'D', 'A', 'A', 'D']; if (h.length !== 32) throw Error('harmony');
    const all = ['D', 'D', ...h, ...h], end = 66 * 3, T = clock(.345, end, 9, .1); buf = new Float64Array(Math.round((T(end) + 2.4) * SR));
    all.forEach((x, i) => { const [r, up] = c[x], t = i * 3, v = i < 34 ? .8 : 1; pizz(T(t), pitch(r) + 12, .75 * v); pizz(T(t), pitch(r), .6 * v);
      if (i < 65) [1, 2].forEach(k => up.split(' ').forEach(p => { bowed(T(t + k) - (k === 1 ? .025 : 0), pitch(p), .11, .26 * v, { att: .02, rel: .09, voices: 2 }); pizz(T(t + k) - (k === 1 ? .025 : 0), pitch(p), .13 * v); })); });
    M.notes.forEach(n => { const two = n.t > 100, len = (T(n.t + n.len) - T(n.t)) * .97, t = T(n.t) + hum(), v = two ? .95 : .85; bowed(t, n.m, len, v); if (two) { bowed(t, n.m + 12, len, .5); celesta(t, n.m + 24, .3); } else horn(t, n.m, len, .22); });
    Q.notes.forEach(n => { const t = T(n.t) + hum(); bowed(t, n.m, .13, .36, { att: .015, rel: .1, voices: 3 }); celesta(t, n.m + (n.t > 100 ? 12 : 0), .5, 1); });
    ['D4', 'F#4', 'A4', 'D5'].forEach(p => bowed(T(195), pitch(p), .95, .3, { rel: .5 })); triangle(T(195), .03);
    return finish(.6, .16);
  },
  () => { // Rondo alla Turca, K. 331: minor theme, answer, and the major refrain
    const up = 'C5:2 r:2 D5 C5 B4 C5 | E5:2 r:2 F5 E5 D#5 E5 | B5 A5 G#5 A5 B5 A5 G#5 A5 | ', w = 'B5:2 [F#5 A5]:2 [E5 G5]:2 [F#5 A5]:2 | ', pick = 'B4 A4 G#4 A4 | ';
    const one = up + 'C6:4 A5:2 C6:2 | ' + w + w + 'B5:2 [F#5 A5]:2 [E5 G5]:2 [D#5 F#5]:2 | E5:4 ';
    const g = '[E5 G5]:2 [E5 G5]:2 A5 G5 F5 E5 | ', a = '[C5 E5]:2 [C5 E5]:2 F5 E5 D5 C5 | ', cd = '[A4 C5]:2 [B4 D5]:2 | ';
    const mid = '[C5 E5]:2 [D5 F5]:2 | ' + g + '[B4 D5]:4 [C5 E5]:2 [D5 F5]:2 | ' + g + '[B4 D5]:4 ' + cd + a + '[G#4 B4]:4 ' + cd + a + '[G#4 B4]:4 ' + pick;
    const back = up + 'C6:4 A5:2 B5:2 | C6:2 B5:2 A5:2 G#5:2 | A5:2 E5:2 F5:2 D5:2 | C5:4 B4:3 A4 | A4:4 ';
    const o = s => s.replace(/([A-G]#?)(\d)/g, (_, n, k) => `[${n}${k - 1} ${n}${k}]`);
    const top = o('C#6:4 A5:2 B5:2 | C#6:2 B5:2 A5:2 G#5:2 | F#5:2 G#5:2 A5:2 B5:2 | G#5:2 E5:2 A5:2 B5:2 | C#6:4 A5:2 B5:2 | C#6:2 B5:2 A5:2 G#5:2 | F#5:2 B5:2 G#5:2 E5:2 | A5:4 ');
    const R = score(pick + one + pick + one + mid + back + o('A5:2 B5:2 | ') + top + o('A5:2 B5:2 | ') + top + 'r:4 |', 8);
    const am = 'A3:2 [C4 E4]:2 [C4 E4]:2 [C4 E4]:2 | ', a2 = 'A3:2 [C4 E4]:2 A3:2 [C4 E4]:2 | ', em = 'E3:2 [B3 E4]:2 [B3 E4]:2 [B3 E4]:2 | ';
    const l1 = am + am + a2 + am + em + em + 'E3:2 [B3 E4]:2 B2:2 [B3 D#4]:2 | [E3 B3]:4 r:4 | ';
    const cc = 'C3:2 C4:2 E3:2 E4:2 | [G3 B3]:4 r:4 | ', aa = 'A2:2 A3:2 C3:2 C4:2 | [E3 B3]:4 r:4 | ';
    const lb = am + am + a2 + 'F3:2 [A3 D#4]:2 [A3 D#4]:2 [A3 D#4]:2 | E3:2 [A3 E4]:2 D3:2 [F3 B3]:2 | C3:2 [E3 A3]:2 D3:2 [F3 B3]:2 | E3:2 [A3 C4]:2 E3:2 [G#3 D4]:2 | [A2 A3]:4 r:4 | ';
    const mj = (r, c) => `[${r}]:2 [${c}]:2 [${c}]:2 [${c}]:2 | `, AA = mj('A2 E3 A3 C#4', 'C#4 E4'), DD = mj('D3 A3 D4 F#4', 'D4 F#4'), EE = mj('E3 B3 E4 G#4', 'D4 E4');
    const lt = AA + AA + DD + EE + AA + AA + '[B2 F#3 B3 D4]:4 [E3 B3 D4 G#4]:4 | [A2 E3 A3 C#4]:4 r:4 | ';
    const L = score('r:4 | ' + l1 + l1 + cc + cc + aa + aa + lb + lt + lt, 8);
    if (R.end !== L.end) throw Error('hands differ ' + R.end + ' ' + L.end);
    const T = clock(.116, R.end - 4, 8, .06); buf = new Float64Array(Math.round((T(R.end - 4) + 2.2) * SR));
    const maj = 4 + 8 * 32 - 4, vol = t => t >= maj ? .82 : t >= 68 && t < 132 ? .5 : t >= 132 && t < 192 ? .7 : .6;
    R.notes.forEach(n => { const v = vol(n.t) * (n.len > 1 && (n.t - 4) % 4 === 0 ? 1.1 : .95) * (1 + .05 * rnd()); piano(T(n.t) + hum(), n.m, (T(n.t + n.len) - T(n.t)) * (n.len > 1 ? .72 : .95), n.of > 1 && n.j === 0 ? v * .7 : v); });
    [0, 1].forEach(r => [4, 5].forEach(b => { const t = T(4 + (r * 8 + b) * 8); piano(t - .075, pitch('G5'), .05, .4); piano(t - .037, pitch('A5'), .05, .42); }));
    L.notes.forEach(n => { const roll = n.of === 4 ? n.j * .018 - .03 : 0; piano(T(n.t) + roll + hum(), n.m, (T(n.t + n.len) - T(n.t)) * (n.of === 4 ? 1.1 : .7), vol(n.t) * (n.of > 1 ? .5 : .68)); });
    for (let t = maj + 4; t < R.end - 4; t += 4) { const first = (t - 4) % 8 === 0; drum(T(t), first ? .11 : .05, first ? 130 : 170); triangle(T(t), first ? .03 : .016); }
    return finish(.32, .15);
  },
  () => { // Ode to Joy, Symphony No. 9: quiet horn first, then the orchestra
    const a = x => x + 'F#4:2 G4:2 A4:2 | A4:2 G4:2 F#4:2 E4:2 | D4:2 D4:2 E4:2 F#4:2 | ', h = 'F#4:3 E4 E4:4 | ', e = 'E4:3 D4 D4:4 | ';
    const b = 'E4:2 E4:2 F#4:2 D4:2 | E4:2 F#4 G4 F#4:2 D4:2 | E4:2 F#4 G4 F#4:2 E4:2 | D4:2 E4:2 A3:2 F#4:2 | ';
    const M = score('r:0 | '.replace('r:0', '') + a('F#4:2 ') + h + a('F#4:2 ') + e + a('F#4:2 ') + h + a('F#4:2 ') + e + b + a('~F#4:2 ') + e, 8);
    const T = clock(.232, M.end, 8, .16), end = M.end; if (end !== 24 * 8) throw Error('length ' + end);
    buf = new Float64Array(Math.round((T(end) + 2.4) * SR));
    M.notes.forEach(n => { const len = (T(n.t + n.len) - T(n.t)) * .93, t = T(n.t) + hum(), full = n.t >= 64, late = n.t >= 126, acc = 1 + (n.t % 8 === 0 ? .08 : 0);
      if (!full) { horn(t, n.m, len, .62 * acc); bowed(t, n.m - 12, len, .4); }
      else { bowed(t, n.m, len, .7 * acc); bowed(t, n.m + 12, len, (late ? .8 : .6) * acc); horn(t, n.m, len, late ? .55 : .38); if (late) celesta(t, n.m + 24, .22); } });
    const C = { D: ['D3', 'F#3 A3 D4'], A: ['A2', 'E3 A3 C#4'], A7: ['A2', 'E3 G3 C#4'], b: ['B2', 'F#3 B3 D4'], G: ['G2', 'D3 G3 B3'], E: ['E3', 'E3 G#3 B3'] };
    const A1 = ['D', 'D', 'D', 'A', 'b', 'A', 'D', 'A'], A2 = ['D', 'D', 'D', 'A', 'b', 'A', 'A7', 'D'], B1 = ['A', 'D', 'A', 'D', 'A', 'b', 'b', 'A'];
    [...A1, ...A2, ...A1, ...A2, ...B1, ...A2].forEach((x, i) => { const [r, up] = C[x], t = i * 4, full = i >= 16; if (i < 8) return;
      up.split(' ').forEach(p => bowed(T(t), pitch(p) + (full ? 12 : 0), (T(t + 4) - T(t)) * .95, full ? .24 : .16, { att: .1, rel: .2, voices: 3 }));
      if (full) { pizz(T(t), pitch(r) + 12, .7); pizz(T(t + 2), pitch(r) + 12, .45); horn(T(t), pitch(r), (T(t + 4) - T(t)) * .8, .3); if (i % 2 === 0) drum(T(t), i >= 32 ? .16 : .09, x === 'A' ? 110 : 147); } else pizz(T(t), pitch(r) + 12, .4); });
    ['D4', 'F#4', 'A4', 'D5'].forEach(p => bowed(T(188), pitch(p), T(192) - T(188) + .5, .3, { rel: .6 })); drum(T(188), .2, 147); triangle(T(188), .04);
    return finish(.5, .17);
  },
];
const step = []; for (let s = 7; step.length < 89; s += s / 10) step.push(0);   // replaced below by the standard table
[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767].forEach((v, i) => step[i] = v);
function compress(pcm) { // IMA ADPCM, low half of each byte first. Follows the 12 best paths and keeps the most accurate one.
  const o = Buffer.alloc(pcm.length + 1 >> 1), n = pcm.length, KEEP = 12, move = [-1, -1, -1, -1, 2, 4, 6, 8];
  const from = new Uint8Array(n * KEEP), code = new Uint8Array(n * KEEP); let paths = [{ p: 0, ix: 0, e: 0 }];
  for (let i = 0; i < n; i++) {
    const s = pcm[i], next = [];
    paths.forEach((w, j) => {
      const st = step[w.ix], d = s - w.p, sign = d < 0 ? 8 : 0, near = Math.min(7, Math.floor(Math.abs(d) * 4 / st));
      for (let c = Math.max(0, near - 1); c <= Math.min(7, near + 1); c++) {
        const q = (st >> 3) + (c & 4 ? st : 0) + (c & 2 ? st >> 1 : 0) + (c & 1 ? st >> 2 : 0);
        const p = Math.max(-32768, Math.min(32767, sign ? w.p - q : w.p + q)), ix = Math.max(0, Math.min(88, w.ix + move[c]));
        const e = w.e + (s - p) ** 2, same = next.find(v => v.p === p && v.ix === ix);
        if (!same) next.push({ p, ix, e, j, c: c | sign }); else if (e < same.e) { same.e = e; same.j = j; same.c = c | sign; }
      }
    });
    next.sort((a, b) => a.e - b.e); paths = next.slice(0, KEEP);
    paths.forEach((w, j) => { from[i * KEEP + j] = w.j; code[i * KEEP + j] = w.c; });
  }
  for (let i = n - 1, j = 0; i >= 0; i--) { o[i >> 1] |= code[i * KEEP + j] << (i & 1) * 4; j = from[i * KEEP + j]; }
  return [o, 10 * Math.log10(pcm.reduce((a, v) => a + v * v, 0) / paths[0].e)];
}
const arg = process.argv[2];
if (arg === 'pack') {
  const head = Buffer.alloc(32), parts = [head]; let at = 32;
  names.forEach((n, i) => { const b = fs.readFileSync(out(i)), pcm = new Int16Array(b.buffer, b.byteOffset, b.length / 2), [o, snr] = compress(pcm);
    head.writeUInt32LE(at, i * 8); head.writeUInt32LE(pcm.length, i * 8 + 4); at += o.length; parts.push(o); console.log(n, (pcm.length / SR).toFixed(1) + ' s', o.length + ' bytes', 'signal/noise ' + snr.toFixed(1) + ' dB'); });
  fs.writeFileSync(path.join(__dirname, '../pack/classics.bin'), Buffer.concat(parts)); console.log('total', at);
} else {
  const i = +arg, pcm = pieces[i](), b = Buffer.from(pcm.buffer), h = Buffer.alloc(44);
  h.write('RIFF'); h.writeUInt32LE(36 + b.length, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22); h.writeUInt32LE(SR, 24); h.writeUInt32LE(SR * 2, 28); h.writeUInt16LE(2, 32); h.writeUInt16LE(16, 34); h.write('data', 36); h.writeUInt32LE(b.length, 40);
  fs.writeFileSync(path.join(__dirname, "../pack", names[i] + '.wav'), Buffer.concat([h, b])); fs.writeFileSync(out(i), b);
  let pk = 0, e = 0; pcm.forEach(v => { pk = Math.max(pk, Math.abs(v)); e += v * v; }); console.log(names[i], (pcm.length / SR).toFixed(1) + ' s', 'peak', pk, 'rms', Math.round(Math.sqrt(e / pcm.length)));
}
