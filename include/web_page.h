// web_page.h - the dashboard page itself (step 15). One raw string holding:
//   HTML        the layout: header, progress bar, tiles, charts, events, logs
//   CSS         the looks (<style>): light and dark, phone-sized first
//   JavaScript  the code that runs in YOUR BROWSER (<script>), not on the ESP32
//
// The box only hands the page over, then answers two questions:
//   /api/now   the live readings, as JSON, asked every 2 s
//   /log?file= the batch's CSV log, asked every 2 min, for the charts
// The browser does all the drawing and the maths (the drying-rate fit and the
// "done around" guess), so the ESP32 stays free for drying.
//
// No outside libraries: the charts are drawn on a <canvas> by chart() below,
// so the page works even if your phone has no internet, only the home Wi-Fi.

#pragma once

constexpr const char DASHBOARD_PAGE[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Biltong box</title>
<style>
:root{--bg:#f6f4ef;--card:#fff;--ink:#222;--mute:#6b6762;--line:#e2ded5;--acc:#9a3b1e;--warn:#b26a00;--bad:#c62828}
@media(prefers-color-scheme:dark){:root{--bg:#161412;--card:#211e1b;--ink:#eee;--mute:#a39d95;--line:#3a3531;--acc:#e07a52}}
*{box-sizing:border-box}
body{margin:0;font:15px/1.4 system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--ink)}
main{max-width:980px;margin:auto;padding:12px 16px}
header{display:flex;flex-wrap:wrap;gap:8px;align-items:center;justify-content:space-between}
h1{font-size:21px;margin:2px 0}
.pill{padding:3px 12px;border-radius:99px;background:var(--acc);color:#fff;font-size:13px;font-weight:600}
.mute{color:var(--mute);font-size:13px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px;margin:10px 0}
.row{display:flex;justify-content:space-between;gap:8px;flex-wrap:wrap}
.bar{height:14px;background:var(--line);border-radius:7px;overflow:hidden;margin:6px 0}
.bar>div{height:100%;width:0;background:var(--acc);transition:width .5s}
.tiles{display:grid;grid-template-columns:repeat(auto-fill,minmax(145px,1fr));gap:8px}
.tile{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:8px 10px}
.tile b{display:block;font-size:22px;font-weight:600}
.bad{border-color:var(--bad)}.bad b{color:var(--bad)}
.warn{border-color:var(--warn)}
.charts{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:0 10px}
canvas{width:100%;height:170px;display:block;margin-top:6px}
.tl{display:flex;height:24px;border-radius:6px;overflow:hidden;margin-top:6px;background:var(--line)}
.tl div{display:flex;align-items:center;justify-content:center;overflow:hidden;white-space:nowrap;font-size:11px;color:#fff}
table{width:100%;border-collapse:collapse;font-size:13px}
td{padding:4px;border-top:1px solid var(--line);vertical-align:top}
a{color:var(--acc)}
</style></head><body><main>
<header><div><h1>Biltong box</h1><div class="mute" id="sub">connecting&hellip;</div></div><span class="pill" id="phase">&mdash;</span></header>
<div id="banner"></div>
<section class="card">
  <div class="row"><b id="lossTxt">&mdash;</b><span class="mute" id="eta"></span></div>
  <div class="bar"><div id="bar"></div></div>
  <div class="mute" id="lossSub"></div>
</section>
<section class="tiles" id="tiles"></section>
<section class="card"><b>Phases</b><div class="tl" id="tl"></div></section>
<section class="charts">
  <div class="card"><b>Weight lost, %</b><canvas id="cLoss"></canvas></div>
  <div class="card"><b>Air temperature, &deg;C</b><canvas id="cTemp"></canvas></div>
  <div class="card"><b>Humidity, %RH</b><canvas id="cRh"></canvas></div>
  <div class="card"><b>Heater <span style="color:#d9822b">&#9644;</span> and fan <span style="color:#3b82c4">&#9644;</span>, %</b><canvas id="cOut"></canvas></div>
</section>
<section class="card"><b>Events</b> <span class="mute">(newest first)</span><table id="events"></table></section>
<section class="card"><b>Batch logs</b> <span class="mute">(CSV files, newest first)</span><table id="files"></table></section>
<p class="mute">Live readings every 2 s, charts every 2 min. This page only looks: it can't change anything on the box.</p>
</main>
<script>
// ---- small helpers ----
const $ = id => document.getElementById(id);
const fmt = (v, dp, unit) => v == null ? '—' : v.toFixed(dp) + (unit || '');
const PHASE_COLOUR = {'DRYING 1':'#c98b3a','DRYING 2':'#b5562c','FINISHING':'#7a3b1f',
                      'PAUSED':'#8a8580','FAULT':'#c62828','DONE':'#2e7d32','READY':'#8a8580'};
let now = null;        // the latest /api/now answer
let rows = [];         // the current batch's CSV log, one object per row
let fit = null;        // the drying-rate fit: { slope (% per h), gph, etaH }
let logName = '', logAt = 0;

function tile(label, value, sub, cls) {
  return `<div class="tile ${cls || ''}"><span class="mute">${label}</span><b>${value}</b><span class="mute">${sub || ''}</span></div>`;
}
function duration(s) {
  const d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60);
  return d ? `${d} d ${h} h` : h ? `${h} h ${m} min` : `${m} min`;
}

// ---- live readings: every 2 s ----
async function poll() {
  if (document.hidden) return;                 // tab not showing: don't bother the box
  try {
    now = await (await fetch('/api/now', {cache: 'no-store'})).json();
    render();
    const want = now.batchNo ? 'batch_' + String(now.batchNo).padStart(4, '0') + '.csv' : '';
    if (want && (want !== logName || Date.now() - logAt > 120000)) loadLog(want);
  } catch (e) {
    $('sub').textContent = 'no answer from the box - trying again';
  }
}

function render() {
  const n = now;
  $('phase').textContent = n.phase;
  $('phase').style.background = PHASE_COLOUR[n.phase] || '';
  $('sub').textContent = `${n.profile} profile · batch ${n.batchNo || '—'} · ${fmt(n.batchHours, 1, ' h')} in · ${n.mode}` +
                         (n.speed > 1 ? ` · BENCH SPEED x${n.speed}` : '');

  let banner = '';
  if (n.fault) banner += `<div class="card bad"><b>FAULT ${n.fault}</b> ${n.faultText}</div>`;
  for (const w of n.warnings) banner += `<div class="card warn"><b>${w.name}</b> ${w.text}</div>`;
  $('banner').innerHTML = banner;

  const share = n.lossPct == null ? 0 : Math.min(100, n.lossPct / n.targetPct * 100);
  $('bar').style.width = share + '%';
  $('lossTxt').textContent = n.lossPct == null ? 'Weight loss not known' : `${n.lossPct.toFixed(1)} % lost of ${n.targetPct} %`;
  $('lossSub').textContent = n.byWeight
      ? `weighing grade ${n.grade}` + (n.integrityPts != null ? ` (±${n.integrityPts.toFixed(1)} points)` : '')
      : 'no usable weight: this phase ends on time';
  $('eta').textContent = etaText();

  $('tiles').innerHTML =
    tile('Air', fmt(n.tempC, 1, ' °C'), n.aimC != null ? `aim ${n.aimC.toFixed(1)} °C` : '') +
    tile('Humidity', fmt(n.rh, 0, ' %'), n.rhLow != null ? `band ${n.rhLow}–${n.rhHigh} %` : '') +
    tile('Weight', fmt(n.nowG, 0, ' g'), n.startG != null ? `start ${n.startG.toFixed(0)} g` : 'no start weight') +
    tile('Drying rate', fit ? `${fit.gph.toFixed(0)} g/h` : '—', 'last 6 h') +
    tile('Heater', n.heaterPct + ' %', n.heaterBlocked ? 'BLOCKED: ' + n.heaterBlock : `limit now ${n.heaterLimit} %`,
         n.heaterBlocked ? 'warn' : '') +
    tile('Fan', n.fanPct + ' %', n.fanRpm + ' rpm') +
    tile('Door', n.door, '', n.door === 'OPEN' ? 'warn' : '') +
    tile('Box running', duration(n.uptimeS), `Wi-Fi ${n.rssi} dBm`);
}

// ---- the batch log: every 2 min ----
async function loadLog(name) {
  logName = name; logAt = Date.now();
  try {
    const text = await (await fetch('/log?file=' + name, {cache: 'no-store'})).text();
    rows = text.trim().split('\n').slice(1).map(line => {
      const c = line.split(',');
      const num = i => (c[i] === undefined || c[i] === '') ? null : +c[i];   // empty cell -> null (a gap)
      return {h: +c[0] / 3600, phase: c[1], t: num(2), rh: num(3), g: num(4),
              fan: num(5), heat: num(6), loss: num(7), note: c[9] || ''};
    });
  } catch (e) { rows = []; }
  fit = fitRate();
  drawCharts(); drawTimeline(); listEvents(); listFiles();
  if (now) render();
}

// Straight-line fit ("least squares") through the % lost over the last 6 h:
// the slope is the drying rate. Drying slows down as the meat dries, so the
// guess is a bit early - it says "about".
function fitRate() {
  if (!rows.length || !now || now.startG == null) return null;
  const end = rows[rows.length - 1].h;
  const pts = rows.filter(r => r.loss != null && r.h >= end - 6);
  if (pts.length < 10 || end - pts[0].h < 2) return null;
  let sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (const p of pts) { sx += p.h; sy += p.loss; sxx += p.h * p.h; sxy += p.h * p.loss; }
  const k = pts.length, slope = (k * sxy - sx * sy) / (k * sxx - sx * sx);   // % per batch hour
  if (!(slope > 0.02)) return null;
  const last = pts[pts.length - 1];
  return {slope, gph: slope / 100 * now.startG, etaH: (now.targetPct - last.loss) / slope, lastH: last.h, lastLoss: last.loss};
}

function etaText() {
  if (!fit || !now || now.phase === 'DONE') return '';
  if (fit.etaH <= 0) return 'target about reached';
  const realH = fit.etaH / (now.speed || 1);   // bench speed-up: batch hours run faster than real ones
  const at = new Date(Date.now() + realH * 3600e3);
  return `about ${realH < 1 ? Math.round(realH * 60) + ' min' : realH.toFixed(0) + ' h'} to go ` +
         `(around ${at.toLocaleString([], {weekday: 'short', hour: '2-digit', minute: '2-digit'})})`;
}

// ---- charts: lines on a <canvas> ----
// series = [{pts: [[x, y], ...], c: colour, dash: [on, off], w: width}]. y = null leaves a gap.
function chart(id, series, opt = {}) {
  const cv = $(id), ratio = window.devicePixelRatio || 1;
  const W = cv.clientWidth, H = cv.clientHeight;
  cv.width = W * ratio; cv.height = H * ratio;          // sharp on high-resolution screens
  const g = cv.getContext('2d');
  g.scale(ratio, ratio);
  g.font = '11px system-ui';
  g.fillStyle = getComputedStyle(document.body).color;

  const xs = [], ys = [];
  for (const s of series) for (const p of s.pts) if (p[1] != null) { xs.push(p[0]); ys.push(p[1]); }
  if (!xs.length) { g.fillText('no data yet', 40, H / 2); return; }

  const L = 34, R = 8, T = 8, B = 18;                   // margins for the axis labels
  const x1 = Math.max(Math.max(...xs), 0.1);
  let y0 = opt.y0 ?? Math.min(...ys), y1 = opt.y1 ?? Math.max(...ys);
  if (y1 - y0 < 2) { y0 -= 1; y1 += 1; }
  const X = v => L + v / x1 * (W - L - R);
  const Y = v => H - B - (v - y0) / (y1 - y0) * (H - T - B);

  g.strokeStyle = 'rgba(128,128,128,.25)'; g.lineWidth = 1;
  for (let i = 0; i <= 4; i++) {                       // 5 grid lines with values
    const v = y0 + (y1 - y0) * i / 4;
    g.beginPath(); g.moveTo(L, Y(v)); g.lineTo(W - R, Y(v)); g.stroke();
    g.fillText(v.toFixed(y1 - y0 < 10 ? 1 : 0), 2, Y(v) + 4);
  }
  for (let i = 0; i <= 4; i++) {
    const v = x1 * i / 4;
    g.fillText(v.toFixed(x1 < 10 ? 1 : 0) + ' h', Math.min(X(v) - 6, W - 30), H - 4);
  }
  for (const s of series) {
    g.strokeStyle = s.c; g.lineWidth = s.w || 2; g.setLineDash(s.dash || []);
    g.beginPath();
    let penDown = false;
    for (const p of s.pts) {
      if (p[1] == null) { penDown = false; continue; }  // a gap in the data: lift the pen
      penDown ? g.lineTo(X(p[0]), Y(p[1])) : g.moveTo(X(p[0]), Y(p[1]));
      penDown = true;
    }
    g.stroke();
  }
  g.setLineDash([]);
}

function drawCharts() {
  const end = rows.length ? rows[rows.length - 1].h : 1;
  const flat = (y, x2) => [[0, y], [x2, y]];
  const loss = [{pts: rows.map(r => [r.h, r.loss]), c: '#b5562c'}];
  let lossEnd = end;
  if (now) loss.push({pts: flat(now.targetPct, end), c: '#2e7d32', dash: [6, 4], w: 1.5});
  if (fit && fit.etaH > 0) {                            // the guessed path to the target
    lossEnd = fit.lastH + fit.etaH;
    loss[1].pts = flat(now.targetPct, lossEnd);
    loss.push({pts: [[fit.lastH, fit.lastLoss], [lossEnd, now.targetPct]], c: '#b5562c', dash: [3, 4], w: 1.5});
  }
  chart('cLoss', loss, {y0: 0});

  const temp = [{pts: rows.map(r => [r.h, r.t]), c: '#c0392b'}];
  if (now && now.aimC != null) temp.push({pts: flat(now.aimC, end), c: '#888', dash: [6, 4], w: 1.5});
  chart('cTemp', temp);

  const rh = [{pts: rows.map(r => [r.h, r.rh]), c: '#2f7fb8'}];
  if (now && now.rhLow != null) {
    rh.push({pts: flat(now.rhLow, end), c: '#888', dash: [6, 4], w: 1.5});
    rh.push({pts: flat(now.rhHigh, end), c: '#888', dash: [6, 4], w: 1.5});
  }
  chart('cRh', rh);

  chart('cOut', [{pts: rows.map(r => [r.h, r.heat]), c: '#d9822b', w: 1.5},
                 {pts: rows.map(r => [r.h, r.fan]),  c: '#3b82c4', w: 1.5}], {y0: 0, y1: 100});
}

// One coloured block per stretch of the same phase, as wide as its share of the time.
function drawTimeline() {
  const el = $('tl');
  if (rows.length < 2) { el.innerHTML = ''; return; }
  const total = rows[rows.length - 1].h || 1, parts = [];
  for (const r of rows) {
    const last = parts[parts.length - 1];
    if (!last || last.phase !== r.phase) parts.push({phase: r.phase, from: r.h, to: r.h});
    else last.to = r.h;
  }
  for (let i = 0; i < parts.length - 1; i++) parts[i].to = parts[i + 1].from;
  el.innerHTML = parts.map(p => {
    const w = (p.to - p.from) / total * 100;
    return `<div style="width:${w}%;background:${PHASE_COLOUR[p.phase] || '#888'}" title="${p.phase}: ${(p.to - p.from).toFixed(1)} h">${w > 12 ? p.phase : ''}</div>`;
  }).join('');
}

// A note holds event words (lower case: start, change, ...) and then the active
// warnings (UPPER_CASE), and the warnings repeat on every minute's row. So the
// events are: every event word, plus each warning the moment it comes on or off.
function listEvents() {
  const ev = [];
  let before = new Set();
  for (const r of rows) {
    const words = r.note.split(' ').filter(w => w);
    const warns = new Set(words.filter(w => /^[A-Z_]+$/.test(w)));
    const said  = words.filter(w => !warns.has(w));
    if (said.length) ev.push({h: r.h, phase: r.phase, note: said.join(' ')});
    for (const w of warns)  if (!before.has(w)) ev.push({h: r.h, phase: r.phase, note: w + ' on'});
    for (const w of before) if (!warns.has(w))  ev.push({h: r.h, phase: r.phase, note: w + ' off'});
    before = warns;
  }
  $('events').innerHTML = ev.slice(-30).reverse()
      .map(e => `<tr><td>${e.h.toFixed(1)} h</td><td>${e.phase}</td><td>${e.note}</td></tr>`).join('') ||
      '<tr><td class="mute">none yet</td></tr>';
}

async function listFiles() {
  try {
    const files = await (await fetch('/api/files', {cache: 'no-store'})).json();
    files.sort((a, b) => b.name.localeCompare(a.name));
    $('files').innerHTML = files.map(f =>
      `<tr><td><a href="/log?file=${f.name}&download=1">${f.name}</a></td><td>${(f.size / 1024).toFixed(0)} KB</td></tr>`).join('') ||
      '<tr><td class="mute">no logs yet</td></tr>';
  } catch (e) {}
}

poll();
setInterval(poll, 2000);
listFiles();
window.addEventListener('resize', drawCharts);
</script></body></html>
)HTML";
