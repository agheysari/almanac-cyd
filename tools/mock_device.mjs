// A pretend Almanac for working on web/index.html without a board:
//   node tools/mock_device.mjs [port] [picture.png]
// Settings are kept in memory. Open /mock?new=1 to see the page as on a new
// device, /mock to start over.
import http from 'node:http';
import fs from 'node:fs';
import { fileURLToPath } from 'node:url';

const page = fileURLToPath(new URL('../web/index.html', import.meta.url));
const port = +process.argv[2] || 8099, picture = process.argv[3];
const base = () => ({
  lat: 40.7128, lon: -74.006, locSet: true, locName: 'New York', tempF: false, windUnit: 0, h24: true, seconds: true, timeAll: true,
  alarms: [{ h: 7, m: 0, days: 62, on: true, label: 'Work' }, { h: 9, m: 30, days: 65, on: false, label: '' }],
  snoozeMin: 9, ringMin: 10, volume: 70, hourBeep: 0, presets: [3, 5, 10, 25],
  tickers: [{ s: 'SPY', n: '', home: true, above: 750, move: 2.5 }, { s: 'GC=F', n: 'Gold', home: true }, { s: 'BTC-USD', n: 'Bitcoin', home: false }, { s: 'NOPE', n: '', home: true }],
  dates: [{ d: 19610227, r: 1, n: "Mum's birthday" }, { d: 20261225, r: 1, n: 'Christmas Day' }, { d: 20261228, r: 3, n: 'Bin day' }], dateDays: 3, rainPct: 50,
  clocks: [{ n: 'New York', t: 'EST5EDT,M3.2.0,M11.1.0', z: 'America/New_York' }, { n: 'London', t: 'GMT0BST,M3.5.0/1,M10.5.0', z: 'Europe/London' }, { n: 'Tokyo', t: 'JST-9', z: 'Asia/Tokyo' }],
  autoBright: false, darkBrightness: 40, quoteMin: 2, theme: 0, brightness: 200, colorStrength: 50, warmth: 50, nightDim: true, nightClock: true,
  nightFrom: 22, nightTo: 7, nightBrightness: 12, idleMode: 1, idleSec: 60, rotateMask: 295, modules: 510, modulesKnown: 510, cardOrder: [1, 2, 5], iconOrder: [1, 2, 8, 3, 7, 4, 5], flip: false, invert: false,
  led: true, calX0: 200, calX1: 3700, calY0: 240, calY1: 3800, hostname: 'almanac',
  tz: 'EST5EDT,M3.2.0,M11.1.0', tzName: 'America/New_York', webPassSet: false,
});
let cfg = base();
const started = Date.now();
const status = () => ({
  fw: '1.9.1', board: 'A1B2', light: 900, room: 22, notes: [], update: 'ok', ip: '192.168.x.x', ssid: 'your Wi-Fi', rssi: -55, uptime: (Date.now() - started) / 1000 | 0,
  heap: 120000, minHeap: 80000, panel: 'ST7789', frameMs: 60, screen: 'Home', ringing: false, clock: true, clockSet: 1500,
  time: '2026-12-23 10:08:00', nextAlarm: '2026-12-24 07:00:00',
  weather: !(cfg.modules & 2) ? { status: 'off' } : cfg.locSet ? { status: 'ok', temp: 3.4, cond: 'Cloudy', age: 200 } : { status: 'no location' }, quoteStatus: 'ok',
  quotes: cfg.tickers.map((t, i) => t.s === 'NOPE' ? { s: t.s } : { s: t.s, price: 100 + i, pct: i % 2 ? -0.42 : 1.3, cur: 'USD', age: 30 }),
});
http.createServer((q, r) => {
  const u = new URL(q.url, 'http://x'), chunks = [];
  const json = (o, code = 200) => { r.writeHead(code, { 'content-type': 'application/json' }); r.end(JSON.stringify(o)); };
  q.on('data', d => chunks.push(d)).on('end', () => {
    if (u.pathname === '/api/config' && q.method === 'POST') {
      const o = JSON.parse(Buffer.concat(chunks));
      console.log('config', JSON.stringify(o));
      const reboot = 'hostname' in o;
      if (o.webPass) cfg.webPassSet = true;
      if (o.webPassClear) cfg.webPassSet = false;
      delete o.webPass; delete o.webPassClear;
      Object.assign(cfg, o);
      return json({ ok: true, reboot });
    }
    if (u.pathname === '/api/config') return json(cfg);
    if (u.pathname === '/api/status') return json(status());
    if (u.pathname === '/api/action') { console.log('action', u.search); return json({ ok: true }); }
    if (u.pathname === '/api/screen' && picture) { r.writeHead(200, { 'content-type': 'image/png' }); return r.end(fs.readFileSync(picture)); }
    if (u.pathname === '/update') { console.log('update', Buffer.concat(chunks).length); return json({ ok: false, error: 'mock' }, 500); }
    if (u.pathname === '/mock') {
      cfg = base();
      if (u.searchParams.get('new')) Object.assign(cfg, { locSet: false, locName: '', alarms: [], tz: 'UTC0', tzName: 'UTC' });
      r.writeHead(302, { location: '/' });
      return r.end();
    }
    if (u.pathname !== '/') { r.writeHead(404); return r.end(); }
    r.writeHead(200, { 'content-type': 'text/html' });
    r.end(fs.readFileSync(page));
  });
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
