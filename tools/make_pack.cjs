// Prepares everything the sketch embeds or reads from flash. Needs Node.js and ffmpeg.
//   node tools/make_pack.cjs
// - draws simple stand-in artwork (a snowman in four winter scenes) unless pack/ already has your own:
//     pack/bg0..3.bin   466 x 466 RGB565 backgrounds, the glass included
//     pack/Globe.bin    1,760 character frames; the format is described in the README
// - writes WinterWorlds/assets.S, which embeds the backgrounds, music and lettering
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const root = path.join(__dirname, '..'), pack = f => path.join(root, 'pack', f), W = 432, H = 384;
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * Math.min(1, Math.max(0, t)));
const skies = [[[8, 16, 48], [60, 110, 170]], [[40, 24, 80], [235, 130, 110]], [[60, 50, 120], [245, 170, 150]], [[4, 10, 30], [20, 80, 90]]];
const scarves = [[90, 200, 235], [200, 50, 110], [230, 150, 40], [150, 40, 50]];
function background(n) {
  const out = Buffer.alloc(466 * 466 * 2);
  const hill = (x, k) => [285 + 22 * Math.sin(x * .013 + n) + 10 * Math.sin(x * .031 + n * 2), 330 + 14 * Math.sin(x * .017 + 2 + n)][k];
  for (let y = 0; y < 466; y++) for (let x = 0; x < 466; x++) {
    const r = Math.hypot(x - 233, y - 233); let c = mix(skies[n][0], skies[n][1], y / 300);
    for (let k = 0; k < 11; k++) {  // fir trees on the far hill
      const tx = 25 + k * 42 + 9 * Math.sin(k * 7 + n), base = hill(tx, 0) + 8, h = 62 + 26 * Math.sin(k * 5 + n * 3), up = base - y;
      if (up > 0 && up < h && Math.abs(x - tx) < (h - up) * .3 * (.65 + .35 * ((up % 15) < 9 ? 1 : .5))) c = up % 15 > 11 ? [190, 210, 230] : [18, 50, 60];
    }
    if (y > hill(x, 0)) c = mix([150, 175, 215], [190, 205, 230], (y - 285) / 60);
    if (y > hill(x, 1)) c = mix([225, 235, 250], [170, 190, 225], (y - 330) / 110);
    if (r > 212) c = mix(c, [150, 190, 220], .35 + .3 * Math.sin(Math.atan2(y - 233, x - 233) * 3));
    c = mix(c, [0, 0, 0], r - 221);
    out.writeUInt16LE((c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3, (y * 466 + x) * 2);
  }
  return out;
}
function snowman(n, t) {  // t: 0..1 around the loop
  const rgb = Buffer.alloc(W * H * 3), runs = [], sway = 9 * Math.sin(t * 2 * Math.PI), hop = 10 * Math.abs(Math.sin(t * 2 * Math.PI)), cx = 216, wave = 22 * Math.sin(t * 6 * Math.PI);
  const ball = (x, y, bx, by, r) => { const d = Math.hypot(x - bx, y - by); return d < r ? mix([250, 252, 255], [150, 175, 215], (d / r) ** 2 * .7 + (y - by + (x - bx) * .6) / r * .35) : null; };
  const stick = (x, y, x0, y0, x1, y1, w) => { const dx = x1 - x0, dy = y1 - y0, u = Math.min(1, Math.max(0, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy))); return Math.hypot(x - x0 - u * dx, y - y0 - u * dy) < w; };
  for (let y = 0; y < H; y++) {
    let from = -1;
    for (let x = 0; x <= W; x++) {
      let c = null;
      if (x < W) {
        const hx = cx + sway, hy = 150 - hop, by = 220 - hop * .6;
        c = ball(x, y, cx, 305, 62) || c; c = ball(x, y, cx + sway * .5, by, 46) || c;
        if (stick(x, y, cx - 40, by - 8, cx - 98, by - 38 - wave, 3) || stick(x, y, cx + 40, by - 8, cx + 98, by - 38 + wave, 3)) c = [90, 60, 40];
        for (const b of [by - 6, by + 18, 285]) if (Math.hypot(x - cx - sway * .4, y - b) < 5) c = [30, 34, 48];
        c = ball(x, y, hx, hy, 36) || c;
        if (Math.abs(y - hy - 36) < 8 && Math.abs(x - hx) < 33 || x > hx + 12 && x < hx + 26 && y > hy + 36 && y < hy + 82) c = scarves[n];
        if (Math.hypot(x - hx + 12, y - hy + 8) < 4 || Math.hypot(x - hx - 12, y - hy + 8) < 4) c = [20, 22, 34];
        if (x >= hx && x < hx + 30 && Math.abs(y - hy - 4) < 6 * (1 - (x - hx) / 30)) c = [240, 130, 40];
      }
      if (c) { if (from < 0) from = x; c.forEach((v, i) => rgb[(y * W + x) * 3 + i] = Math.max(0, Math.min(255, v))); }
      else if (from >= 0) { runs.push((y << 18 | from << 9 | x) >>> 0); from = -1; }
    }
  }
  const jpg = execFileSync('ffmpeg', ['-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', `${W}x${H}`, '-i', '-', '-frames:v', '1', '-pix_fmt', 'yuvj420p', '-q:v', '5', '-f', 'mjpeg', '-'], { input: rgb });
  const head = Buffer.alloc(4 + runs.length * 4); head.writeUInt16LE(runs.length, 0); head.writeUInt16LE(jpg.length, 2); runs.forEach((v, i) => head.writeUInt32LE(v, 4 + i * 4));
  const p = Buffer.concat([head, jpg, Buffer.alloc((-(head.length + jpg.length)) & 3)]); if (p.length > 20480) throw Error('frame too large'); return p;
}
for (let n = 0; n < 4; n++) if (!fs.existsSync(pack(`bg${n}.bin`))) { fs.writeFileSync(pack(`bg${n}.bin`), background(n)); console.log('drew background', n + 1); }
if (!fs.existsSync(pack('Globe.bin'))) {
  const table = Buffer.alloc(16 + 1761 * 4), parts = [table]; table.write('WW20'); let at = table.length, k = 0;
  for (let n = 0; n < 4; n++) {  // two seconds of movement, repeated through the scene
    const loop = Array.from({ length: 40 }, (_, i) => snowman(n, i / 40));
    for (let i = 0; i < (n ? 480 : 320); i++) { const p = loop[i % 40]; table.writeUInt32LE(at, 16 + k++ * 4); parts.push(p); at += p.length; }
    console.log('drew character', n + 1);
  }
  table.writeUInt32LE(at, 16 + k * 4); table.writeUInt32LE(at, 4); if (at > 0x16e0000) throw Error('Globe.bin does not fit');
  fs.writeFileSync(pack('Globe.bin'), Buffer.concat(parts));
}
const inc = f => `.incbin "${pack(f).replace(/\\/g, '/')}"\n`, four = (a, b) => [0, 1, 2, 3].map(n => inc(a + n + b)).join('');
fs.writeFileSync(path.join(root, 'WinterWorlds', 'assets.S'), `.section .rodata\n.balign 4\n.global globeBG\nglobeBG:\n${four('bg', '.bin')}.balign 4\n.global globeMusic\nglobeMusic:\n${inc('classics.bin')}\n.global greetMask\ngreetMask:\n${four('message', '.raw')}`);
console.log('ready: WinterWorlds/assets.S written');
