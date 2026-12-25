// Compiles the screens and rules with PlatformIO's ESP32 compiler, runs them in
// the interpreter next to this file, and writes a PNG of every screen.
//   node tools/sim/run.mjs [output folder]
// Needs one earlier `pio run` (for the compiler and ArduinoJson).
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import zlib from 'node:zlib';
import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { fileURLToPath } from 'node:url';
import { Cpu } from './xtensa.mjs';

const run = promisify(execFile), here = path.dirname(fileURLToPath(import.meta.url)), root = path.join(here, '..', '..');
const out = path.resolve(process.argv[2] || path.join(os.tmpdir(), 'almanac-sim'));
fs.mkdirSync(out, { recursive: true });
const pio = process.env.PLATFORMIO_CORE_DIR || path.join(os.homedir(), '.platformio');
const say = t => fs.writeSync(1, t + '\n');  // console.log loses its last lines at exit on Windows
const gxx = path.join(pio, 'packages', 'toolchain-xtensa-esp32', 'bin', 'xtensa-esp32-elf-g++' + (process.platform === 'win32' ? '.exe' : ''));
const ws = process.env.PLATFORMIO_WORKSPACE_DIR || path.join(root, '.pio');
const json = process.env.ARDUINOJSON || path.join(ws, 'libdeps', 'cyd', 'ArduinoJson', 'src');

const src = ['gfx', 'fonts', 'model', 'astro', 'screens', 'feeds', 'config'].map(f => path.join(root, 'src', f + '.cpp'));
src.push(path.join(here, 'sim_main.cpp'), path.join(here, 'sim_device.cpp'));
const obj = src.map(f => path.join(out, path.basename(f, '.cpp') + '.o'));
const flags = ['-c', '-Os', '-std=gnu++11', '-mlongcalls', '-fno-exceptions', '-fno-rtti', '-Wall', '-Wextra', '-Wno-missing-field-initializers', '-I' + json, '-I' + path.join(here, 'stub')];
try {
  await Promise.all(src.map((f, i) => run(gxx, [...flags, f, '-o', obj[i]]).then(r => r.stderr && say(r.stderr))));
  await run(gxx, ['-nostartfiles', '-T', path.join(here, 'sim.ld'), ...obj, '-o', path.join(out, 'sim.elf'), '-lm', '-lc', '-lgcc', '-lstdc++']);
} catch (e) { say(e.stderr || e.message); process.exit(1); }

const cpu = new Cpu(path.join(out, 'sim.elf'));
const crc = zlib.crc32;
function png(file, W, H, pixel) {
  const raw = Buffer.alloc((W * 3 + 1) * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const v = pixel(x, y), o = y * (W * 3 + 1) + 1 + x * 3;
    raw[o] = (v >> 11) * 255 / 31; raw[o + 1] = (v >> 5 & 63) * 255 / 63; raw[o + 2] = (v & 31) * 255 / 31;
  }
  const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(crc(b)); return Buffer.concat([l, b, c]); };
  const h = Buffer.alloc(13); h.writeUInt32BE(W); h.writeUInt32BE(H, 4); h[8] = 8; h[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', h), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
cpu.hook('host_log', a => { say(cpu.str(a[0])); return 0; });
const frames = [];
cpu.hook('host_frame', a => {
  const n = cpu.str(a[0]);
  if (!n) return 0;
  const px = cpu.u16.slice(a[1] >> 1, (a[1] >> 1) + 320 * 240);
  frames.push(px);
  png(path.join(out, n + '.png'), 320, 240, (x, y) => px[y * 320 + x]);
  return 0;
});
// the compiler's float division and square root use helper instructions; do them here
const f = new Float32Array(3), i = new Int32Array(f.buffer);
cpu.hook('__divsf3', a => { i[0] = a[0]; i[1] = a[1]; f[2] = f[0] / f[1]; return i[2]; });
for (const n of ['sqrtf', '__ieee754_sqrtf']) cpu.hook(n, a => { i[0] = a[0]; f[2] = Math.sqrt(f[0]); return i[2]; });

const give = file => { const b = fs.readFileSync(path.join(here, 'fixtures', file)), p = cpu.call('sim_alloc', b.length + 1); cpu.u8.set(b, p); cpu.u8[p + b.length] = 0; return p; };
cpu.call('sim_init');
const cities = give('zones.json'), wx = give('weather.json'), q = give('quotes.json'), W = JSON.parse(fs.readFileSync(path.join(here, 'fixtures', 'weather.json')));
const place = JSON.parse(fs.readFileSync(path.join(here, 'fixtures', 'place.json')));
let fails = 0;
for (const [name, ...args] of [['sim_feeds', wx, q], ['sim_tests'], ['sim_sun', wx, Math.round(place.lat * 100), Math.round(place.lon * 100)],
  ['sim_screens', W.current.time], ['sim_calendar', W.current.time], ['sim_zones'], ['sim_cities', cities], ['sim_world', W.current.time], ['sim_timer', W.current.time], ['sim_modules', W.current.time], ['sim_home_tickers', W.current.time], ['sim_tiles', W.current.time], ['sim_order', W.current.time], ['sim_notes', W.current.time], ['sim_themes', W.current.time], ['sim_variants', W.current.time], ['sim_device'], ['sim_off'], ['sim_hour'], ['sim_prices'], ['sim_light']]) {
  const t0 = Date.now(), c0 = cpu.count;
  cpu.call(name, ...args);
  fails = cpu.call('sim_fails');
  say(`${name}: ${((cpu.count - c0) / 1e6).toFixed(1)} M instructions, ${Date.now() - t0} ms`);
}
// overviews, twelve screens each
for (let k = 0; k * 12 < frames.length; k++)
  png(path.join(out, `sheet${k}.png`), 4 * 326, 3 * 246, (x, y) => {
    const f = frames[k * 12 + Math.floor(y / 246) * 4 + Math.floor(x / 326)], u = x % 326, v = y % 246;
    return f && u < 320 && v < 240 ? f[v * 320 + u] : 0x7bef;
  });
say((fails ? `${fails} of ${cpu.call('sim_checks')} checks FAILED` : `all ${cpu.call('sim_checks')} checks passed`) + ' - pictures in ' + out);
process.exit(fails ? 1 : 0);
