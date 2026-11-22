// web_page.h - the dashboard page itself (step 15). One raw string holding:
//   HTML        the layout: front panel, progress chart, climate charts, phases, logs
//   CSS         the looks (<style>): the Droog brand from marketing/droog.html,
//               light and dark, phone-sized first
//   JavaScript  the code that runs in YOUR BROWSER (<script>), not on the ESP32
//
// The box only hands the page over, then answers two questions:
//   /api/now   the live readings, as JSON, asked every 2 s
//   /log?file= the batch's CSV log, asked every 2 min, for the charts
// The browser does all the drawing and the maths (the drying-rate fit and the
// "done around" guess), so the ESP32 stays free for drying.
//
// The charts are SVG drawn by drawChart() below - no chart library. The brand
// fonts come from Google Fonts when the phone has internet; without it the page
// falls back to the phone's own fonts and still works on the home Wi-Fi alone.

#pragma once

constexpr const char DASHBOARD_PAGE[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Droog &middot; live</title>
<link rel="preconnect" href="https://fonts.googleapis.com"><link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<!-- media="print" then onload: the fonts load in the background and never hold the page up -->
<link rel="stylesheet" media="print" onload="this.media='all'"
      href="https://fonts.googleapis.com/css2?family=Big+Shoulders+Display:wght@600;800;900&family=Instrument+Sans:wght@400;500;600&family=JetBrains+Mono:wght@400;500&display=swap">
<style>
:root{--bg:#F7F5F1;--surface:#EEE9E2;--ink:#1E1A18;--muted:#675E58;--line:#DCD5CC;
  --meat:#7A1F24;--heat:#C27F1F;--ok:#4C7A38;--cool:#3A68A8;--fault:#B83A30;
  --panel:#211B1B;--panel-ink:#EFE9E2;--panel-muted:#9A8F88;
  --display:"Big Shoulders Display","Arial Narrow","Roboto Condensed",sans-serif;
  --body:"Instrument Sans",system-ui,-apple-system,"Segoe UI",sans-serif;
  --mono:"JetBrains Mono",ui-monospace,"Cascadia Mono",Consolas,monospace}
@media (prefers-color-scheme:dark){:root{--bg:#141011;--surface:#1E1819;--ink:#F1ECE6;--muted:#A99E96;--line:#352C2B;
  --meat:#D96F73;--heat:#E3A54A;--ok:#7DB061;--cool:#73A0DD;--fault:#E5675C;
  --panel:#0C0909;--panel-ink:#EFE9E2;--panel-muted:#8E837C;color-scheme:dark}}
*{box-sizing:border-box}
body{background:var(--bg);color:var(--ink);font-family:var(--body);font-size:16px;line-height:1.55;margin:0}
.wrap{max-width:1120px;margin:0 auto;padding:0 max(16px,env(safe-area-inset-left,0px)) 0 max(16px,env(safe-area-inset-right,0px))}
h1,h2,h3{font-family:var(--display);font-weight:800;line-height:1;margin:0;text-transform:uppercase;letter-spacing:.005em}
h1{font-size:clamp(54px,9vw,104px);font-weight:900;line-height:.9}
h1 em,h2 em{font-style:normal;color:var(--meat)}
h2{font-size:clamp(32px,4.6vw,46px)}
h3{font-size:24px;letter-spacing:.02em}
p{margin:0}
.eyebrow{font-family:var(--mono);font-size:12px;letter-spacing:.14em;text-transform:uppercase;color:var(--meat)}
.lede{color:var(--muted);max-width:60ch}
.num{font-family:var(--mono);font-variant-numeric:tabular-nums}
section{padding-block:52px;border-top:1px solid var(--line)}
.top{display:flex;justify-content:space-between;align-items:center;padding-block:18px;gap:12px;flex-wrap:wrap}
.brand{font-family:var(--display);font-weight:900;font-size:30px;letter-spacing:.06em;text-transform:uppercase}
.brand span{color:var(--meat)}
.tag{font-family:var(--mono);font-size:12px;letter-spacing:.08em;text-transform:uppercase;border:1px solid var(--line);
  padding:6px 12px;border-radius:999px;color:var(--muted);display:inline-flex;gap:8px;align-items:center}
.dot{width:8px;height:8px;border-radius:50%;background:var(--muted)}
.dot.live{background:var(--ok)}.dot.lost{background:var(--fault)}
.hero{display:grid;grid-template-columns:minmax(0,1.1fr) minmax(0,.9fr);gap:44px;align-items:center;padding-block:24px 56px}
.hero .lede{font-size:18px;margin-top:20px}
.stats{display:flex;flex-wrap:wrap;gap:26px;margin-top:30px}
.stat b{display:block;font-family:var(--display);font-weight:800;font-size:40px;line-height:1}
.stat small{font-size:13px;color:var(--muted)}
.panel{background:var(--panel);color:var(--panel-ink);border-radius:18px;padding:24px}
.panel-head{display:flex;justify-content:space-between;gap:10px;font-family:var(--mono);font-size:12px;color:var(--panel-muted);letter-spacing:.06em;text-transform:uppercase}
.leds{display:grid;grid-template-columns:repeat(6,1fr);gap:8px;margin:22px 0 24px}
.led{display:flex;flex-direction:column;align-items:center;gap:8px;font-family:var(--mono);font-size:10px;letter-spacing:.04em;text-transform:uppercase;color:var(--panel-muted);text-align:center}
.led i{width:16px;height:16px;border-radius:50%;background:#3a3132;display:block}
.led.on i,.led.blink i{background:var(--c)}
.led.on,.led.blink{color:var(--panel-ink)}
.led.blink i{box-shadow:0 0 0 4px color-mix(in srgb,var(--c) 22%,transparent)}
@media (prefers-reduced-motion:no-preference){.led.blink i{animation:pulse 1.6s ease-in-out infinite}}
@keyframes pulse{50%{opacity:.35}}
.read{display:grid;grid-template-columns:1fr 1fr;gap:1px;background:#3a3132;border-radius:10px;overflow:hidden}
.read div{background:var(--panel);padding:14px 16px}
.read small{display:block;font-size:11px;color:var(--panel-muted);font-family:var(--mono);letter-spacing:.06em;text-transform:uppercase}
.read b{font-family:var(--mono);font-weight:500;font-size:26px;font-variant-numeric:tabular-nums}
.bar{height:8px;border-radius:4px;background:#3a3132;margin-top:18px;overflow:hidden}
.bar span{display:block;height:100%;width:0;background:#E3A54A;border-radius:4px;transition:width .6s}
.bar-label{display:flex;justify-content:space-between;gap:10px;font-family:var(--mono);font-size:12px;color:var(--panel-muted);margin-top:8px}
.panel-note{font-family:var(--mono);font-size:12px;color:var(--panel-muted);margin-top:16px;display:flex;flex-wrap:wrap;gap:6px 16px}
.panel-note b{color:var(--panel-ink);font-weight:500}
.alerts:empty{display:none}
.alert{border-left:4px solid var(--heat);background:var(--surface);padding:12px 16px;margin-bottom:10px;font-size:15px}
.alert.fault{border-left-color:var(--fault)}
.alert b{font-family:var(--mono);font-weight:500;letter-spacing:.06em;margin-right:8px}
.chart{background:var(--surface);border-radius:16px;padding:16px 14px 8px;margin-top:24px}
.chart svg{display:block;width:100%;height:auto}
.chart text{font-family:var(--mono);font-size:11px;fill:var(--muted)}
.chart .tl{font-size:12px;fill:var(--ink)}
.chart-head{display:flex;justify-content:space-between;align-items:baseline;gap:10px;flex-wrap:wrap;margin:0 4px 8px}
.chart-head h3{font-size:22px}
.key{font-family:var(--mono);font-size:12px;color:var(--muted);display:flex;gap:14px;flex-wrap:wrap}
.key i{display:inline-block;width:14px;height:3px;border-radius:2px;vertical-align:middle;margin-right:6px}
.chart-cap{font-size:13px;color:var(--muted);margin-top:12px}
.split{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:0 22px}
.phases{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:2px;margin-top:32px;border-radius:14px;overflow:hidden}
.ph{background:var(--surface);padding:22px 20px}
.ph .k{font-family:var(--mono);font-size:11px;letter-spacing:.1em;text-transform:uppercase;color:var(--muted)}
.ph h3{margin:8px 0 14px;font-size:26px}
.ph dl{margin:0;display:grid;grid-template-columns:auto 1fr;gap:4px 14px;font-size:14px}
.ph dt{color:var(--muted)}
.ph dd{margin:0;font-family:var(--mono);font-variant-numeric:tabular-nums}
.ph.cur{background:var(--meat);color:#fff}
.ph.cur .k,.ph.cur dt{color:rgba(255,255,255,.75)}
.ph.past{opacity:.75}
.specs{width:100%;border-collapse:collapse;margin-top:24px;font-size:15px}
.specs th{text-align:left;font-weight:500;color:var(--muted);padding:11px 20px 11px 0;width:22%;vertical-align:top;border-bottom:1px solid var(--line);font-family:var(--mono);font-size:13px}
.specs td{padding:11px 0;border-bottom:1px solid var(--line)}
.specs tr:first-child td,.specs tr:first-child th{border-top:1px solid var(--line)}
.specs a{color:var(--meat)}
footer{padding-block:48px;border-top:1px solid var(--line);display:flex;justify-content:space-between;gap:24px;flex-wrap:wrap;align-items:end}
footer .brand{font-size:52px}
footer p{color:var(--muted);font-size:14px;max-width:46ch}
@media (max-width:860px){.hero,.split{grid-template-columns:minmax(0,1fr)}.phases{grid-template-columns:repeat(2,minmax(0,1fr))}section{padding-block:40px}}
@media (max-width:480px){.phases{grid-template-columns:minmax(0,1fr)}.leds{grid-template-columns:repeat(3,1fr);row-gap:16px}
  .read b{font-size:22px}.stat b{font-size:32px}.stats{gap:20px}}
</style></head><body>
<div class="wrap">
  <header class="top">
    <div class="brand">Droog<span>.</span></div>
    <div class="tag"><i class="dot" id="dot"></i><span id="tag">connecting&hellip;</span></div>
  </header>

  <div class="hero">
    <div>
      <p class="eyebrow" id="eyebrow">Live from the box</p>
      <h1 style="margin-top:14px" id="headline">&mdash;</h1>
      <p class="lede" id="lede"></p>
      <div class="stats">
        <div class="stat"><b class="num" id="sAir">&mdash;</b><small>air</small></div>
        <div class="stat"><b class="num" id="sRh">&mdash;</b><small>humidity</small></div>
        <div class="stat"><b class="num" id="sRate">&mdash;</b><small>drying rate, last 6 h</small></div>
        <div class="stat"><b class="num" id="sLeft">&mdash;</b><small>to go</small></div>
      </div>
    </div>
    <div class="panel" id="panel">
      <div class="panel-head"><span id="pBatch">&mdash;</span><span id="pHours"></span></div>
      <div class="leds" id="leds"></div>
      <div class="read">
        <div><small>Air</small><b id="rAir">&mdash;</b></div>
        <div><small>Humidity</small><b id="rRh">&mdash;</b></div>
        <div><small>Weight</small><b id="rWeight">&mdash;</b></div>
        <div><small>Lost</small><b id="rLost">&mdash;</b></div>
      </div>
      <div class="bar"><span id="bar"></span></div>
      <div class="bar-label"><span id="barL"></span><span id="barR"></span></div>
      <div class="panel-note" id="pNote"></div>
    </div>
  </div>

  <div class="alerts" id="alerts"></div>

  <section>
    <p class="eyebrow">Progress</p>
    <h2 style="margin-top:10px">How dry it <em>is</em></h2>
    <div class="chart">
      <div class="chart-head"><h3>Weight lost</h3>
        <div class="key"><span><i style="background:var(--meat)"></i>lost</span><span><i style="background:var(--muted)"></i>target</span><span><i style="background:var(--meat);opacity:.5"></i>forecast</span></div></div>
      <div id="cLoss"></div>
    </div>
    <p class="chart-cap" id="lossCap">The shaded bands are the drying phases. The forecast is a straight line through the last 6 hours; drying slows as it goes, so treat it as "about".</p>
  </section>

  <section>
    <p class="eyebrow">Climate</p>
    <h2 style="margin-top:10px">Holding the <em>air</em></h2>
    <div class="split">
      <div class="chart">
        <div class="chart-head"><h3>Temperature</h3>
          <div class="key"><span><i style="background:var(--heat)"></i>air</span><span><i style="background:var(--muted)"></i>aim</span></div></div>
        <div id="cTemp"></div>
      </div>
      <div class="chart">
        <div class="chart-head"><h3>Humidity</h3>
          <div class="key"><span><i style="background:var(--cool)"></i>air</span><span><i style="background:var(--cool);opacity:.3;height:8px"></i>band</span></div></div>
        <div id="cRh"></div>
      </div>
    </div>
    <div class="chart">
      <div class="chart-head"><h3>Heater and fan</h3>
        <div class="key"><span><i style="background:var(--heat)"></i>heater %</span><span><i style="background:var(--cool)"></i>fan %</span></div></div>
      <div id="cOut"></div>
    </div>
  </section>

  <section>
    <p class="eyebrow">The drying recipe</p>
    <h2 style="margin-top:10px">Where it's <em>at</em></h2>
    <div class="phases" id="phases"></div>
  </section>

  <section>
    <p class="eyebrow">Batch log</p>
    <h2 style="margin-top:10px">What <em>happened</em></h2>
    <table class="specs" id="events"></table>
    <h3 style="margin-top:40px">Log files</h3>
    <table class="specs" id="files"></table>
  </section>

  <footer>
    <div class="brand">Droog<span>.</span></div>
    <p>Live from your biltong box. Readings every 2 s, charts every 2 min. This page only looks: it can't start, stop or heat anything.</p>
  </footer>
</div>

<script>
// ===================== helpers =====================
const $ = id => document.getElementById(id);
const fmt = (v, dp, unit) => v == null ? '—' : v.toFixed(dp) + (unit || '');
const css = name => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
// The box's phase names, and what the page calls them (the marketing names).
const NAME  = {'READY':'Ready','DRYING 1':'Surface','DRYING 2':'Drying','FINISHING':'Finishing','DONE':'Done','PAUSED':'Paused','FAULT':'Fault'};
const SHORT = {'DRYING 1':'SURFACE','DRYING 2':'DRYING','FINISHING':'FINISH','PAUSED':'DOOR','FAULT':'FAULT','DONE':'DONE','READY':'READY'};
const DRYING = ['DRYING 1', 'DRYING 2', 'FINISHING'];

let now = null;            // the latest /api/now answer
let rows = [];             // the current batch's CSV log, one object per row
let fit = null;            // the drying-rate fit
let logName = '', logAt = 0;

function duration(h) {
  if (h == null) return '—';
  if (h < 1) return Math.round(h * 60) + ' min';
  if (h < 48) return h.toFixed(h < 10 ? 1 : 0) + ' h';
  return (h / 24).toFixed(1) + ' days';
}
function clock(hoursFromNow) {
  return new Date(Date.now() + hoursFromNow * 3600e3)
    .toLocaleString([], {weekday: 'short', hour: '2-digit', minute: '2-digit'});
}

// ===================== live readings: every 2 s =====================
async function poll() {
  if (document.hidden) return;                       // tab not showing: leave the box alone
  try {
    now = await (await fetch('/api/now', {cache: 'no-store'})).json();
    $('dot').className = 'dot live';
    render();
    const want = now.batchNo ? 'batch_' + String(now.batchNo).padStart(4, '0') + '.csv' : '';
    if (want && (want !== logName || Date.now() - logAt > 120000)) loadLog(want);
  } catch (e) {
    $('dot').className = 'dot lost';
    $('tag').textContent = 'no answer from the box';
  }
}

function render() {
  const n = now, drying = DRYING.includes(n.dryingPhase);
  const realLeftH = fit && fit.etaH > 0 ? fit.etaH / (n.speed || 1) : null;   // bench speed-up runs the batch clock fast

  $('tag').textContent = `${n.mode} · ${n.speed > 1 ? 'bench speed x' + n.speed : 'biltong.local'}`;
  $('eyebrow').textContent = n.batchNo ? `Batch ${n.batchNo} · ${cap(n.profile)} profile` : 'Live from the box';

  // The big headline: the phase, the marketing way.
  const word = NAME[n.phase] || n.phase;
  $('headline').innerHTML = n.phase === 'DONE' ? 'Biltong <em>ready</em>'
                          : n.phase === 'READY' ? 'Ready to <em>hang</em>'
                          : n.phase === 'FAULT' ? `Fault <em>${n.fault}</em>`
                          : n.phase === 'PAUSED' ? 'Door <em>open</em>'
                          : `${word}<em>.</em>`;

  let lede = '';
  if (n.phase === 'READY') lede = `Hang the strips, pick a profile with a short press, then hold the button to start. Profile now: ${cap(n.profile)}.`;
  else if (n.phase === 'DONE') lede = `Done: ${fmt(n.lossPct, 1, ' %')} lost after ${duration(n.batchHours)}. The fan keeps the air moving until you unload.`;
  else if (n.phase === 'PAUSED') lede = 'The door is open, so drying is paused and the heater is off. Shut it and it carries on where it left off.';
  else if (n.phase === 'FAULT') lede = n.faultText + '.';
  else lede = `Holding ${fmt(n.aimC, 1, ' °C')} and ${n.rhLow}–${n.rhHigh} % humidity.` +
              (realLeftH != null ? ` About ${duration(realLeftH)} to go: done around ${clock(realLeftH)}.` : '');
  $('lede').textContent = lede;

  $('sAir').textContent  = fmt(n.tempC, 1, '°');
  $('sRh').textContent   = fmt(n.rh, 0, '%');
  $('sRate').textContent = fit ? fit.gph.toFixed(0) + ' g/h' : '—';
  $('sLeft').textContent = realLeftH != null ? duration(realLeftH) : '—';

  // ---- the front panel: the same 6 LEDs the box shows ----
  $('pBatch').textContent = n.batchNo ? `Batch ${n.batchNo} · ${cap(n.profile)}` : cap(n.profile);
  $('pHours').textContent = drying || n.phase === 'DONE' ? duration(n.batchHours) + ' running' : '';
  $('leds').innerHTML = leds(n).map(([label, colour, state]) =>
      `<div class="led ${state}" style="--c:${colour}"><i></i>${label}</div>`).join('');
  $('rAir').textContent    = fmt(n.tempC, 1, ' °C');
  $('rRh').textContent     = fmt(n.rh, 0, ' %');
  $('rWeight').textContent = n.nowG == null ? '—' : (n.nowG / 1000).toFixed(2) + ' kg';
  $('rLost').textContent   = fmt(n.lossPct, 0, ' %');
  $('bar').style.width = n.lossPct == null ? '0' : Math.min(100, n.lossPct / n.targetPct * 100) + '%';
  $('barL').textContent = n.lossPct == null ? `target ${n.targetPct} %` : `${n.lossPct.toFixed(1)} % of ${n.targetPct} % target`;
  $('barR').textContent = realLeftH != null ? 'done ≈ ' + clock(realLeftH) : (n.byWeight ? '' : 'on time');
  $('pNote').innerHTML =
      `<span>Heater <b>${n.heaterPct} %</b>${n.heaterBlocked ? ' (blocked: ' + n.heaterBlock + ')' : n.heaterLimit < 100 ? ' (held ≤ ' + n.heaterLimit + ' %)' : ''}</span>` +
      `<span>Fan <b>${n.fanPct} %</b> ${n.fanRpm} rpm</span><span>Door <b>${n.door}</b></span><span>Wi-Fi <b>${n.rssi} dBm</b></span>`;

  // ---- faults and warnings ----
  let a = '';
  if (n.fault) a += `<div class="alert fault"><b>FAULT ${n.fault}</b>${n.faultText}.</div>`;
  for (const w of n.warnings) a += `<div class="alert"><b>${w.name}</b>${w.text}</div>`;
  $('alerts').innerHTML = a;

  drawPhases();
}

const cap = s => s ? s[0] + s.slice(1).toLowerCase() : '';

// The LED rules from main.cpp renderLeds(): [label, colour, '', 'on' or 'blink'].
function leds(n) {
  const amber = '#E3A54A', out = [['Power', '#7DB061', n.phase === 'PAUSED' ? 'blink' : 'on']];
  const names = ['Surface', 'Drying', 'Finish'];
  if (n.dryingPhase === 'READY') {
    const sel = ['WET', 'MEDIUM', 'DRY'].indexOf(n.profile);          // READY: shows the chosen profile
    names.forEach((x, i) => out.push([x, amber, i === sel ? 'on' : '']));
  } else {
    const stage = {'DRYING 1': 0, 'DRYING 2': 1, 'FINISHING': 2}[n.dryingPhase] ?? 3;   // DONE = all three finished
    names.forEach((x, i) => out.push([x, amber, i < stage ? 'on' : i === stage ? 'blink' : '']));
  }
  out.push(['Done', '#73A0DD', n.dryingPhase === 'DONE' ? 'on' : '']);
  out.push(['Fault', '#E5675C', n.phase === 'FAULT' ? 'blink' : '']);
  return out;
}

// ===================== the batch log: every 2 min =====================
async function loadLog(name) {
  logName = name; logAt = Date.now();
  try {
    const text = await (await fetch('/log?file=' + name, {cache: 'no-store'})).text();
    rows = text.trim().split('\n').slice(1).map(line => {
      const c = line.split(',');
      const num = i => (c[i] === undefined || c[i] === '') ? null : +c[i];   // empty cell -> null (a gap)
      return {h: +c[0] / 3600, phase: c[1], t: num(2), rh: num(3), g: num(4),
              fan: num(5), heat: num(6), loss: num(7), note: c[9] || ''};
    }).filter(r => !isNaN(r.h));
  } catch (e) { rows = []; }
  fit = fitRate();
  drawCharts(); listEvents(); listFiles();
  if (now) render();
}

// A straight line ("least squares") through the % lost over the last 6 h: its
// slope is the drying rate, and where it meets the target is the forecast.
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

// Stretches of the same phase: [{phase, from, to}], for the bands and the phase cards.
function phaseRuns() {
  const runs = [];
  for (const r of rows) {
    const last = runs[runs.length - 1];
    if (!last || last.phase !== r.phase) runs.push({phase: r.phase, from: r.h, to: r.h});
    else last.to = r.h;
  }
  for (let i = 0; i < runs.length - 1; i++) runs[i].to = runs[i + 1].from;
  return runs;
}

// ===================== charts (SVG) =====================
// Thin a long series down to about n points (averaging each group), so a 5-day
// log of 7,000 rows draws as quickly as a short one.
function thin(pts, n) {
  if (pts.length <= n) return pts;
  const k = Math.ceil(pts.length / n), out = [];
  for (let i = 0; i < pts.length; i += k) {
    const g = pts.slice(i, i + k), ok = g.filter(p => p[1] != null);
    const avg = j => ok.reduce((s, p) => s + p[j], 0) / ok.length;
    out.push(ok.length ? g[0].map((_, j) => j === 0 ? g[0][0] : avg(j)) : [g[0][0], null]);
  }
  return out;
}
// "Nice" steps for the axes: 1, 2, 5, 10 ... and 1, 2, 3, 6, 12 h, then days.
function niceStep(range, most) {
  for (const s of [0.5, 1, 2, 2.5, 5, 10, 20, 25, 50]) if (range / s <= most) return s;
  return 100;
}
function timeStep(hours) {
  for (const s of [0.25, 0.5, 1, 2, 3, 6, 12, 24, 48, 72]) if (hours / s <= 6) return s;
  return 168;
}

// spec: {h, x1, y0, y1, unit, label, bands, areas, lines, hlines, marks}
function drawChart(id, spec) {
  const box = $(id), W = Math.max(280, box.clientWidth), H = spec.h || 240;
  const L = 42, R = 14, T = 24, B = 26;
  const x1 = Math.max(spec.x1, 0.25);
  const ystep = niceStep(spec.y1 - spec.y0, 5);
  const y0 = Math.floor(spec.y0 / ystep) * ystep, y1 = Math.ceil(spec.y1 / ystep) * ystep;
  const X = v => (L + v / x1 * (W - L - R)).toFixed(1);
  const Y = v => (H - B - (v - y0) / (y1 - y0 || 1) * (H - T - B)).toFixed(1);
  const path = pts => {                       // "M x y L x y ..." with a fresh M after every gap
    let d = '', pen = false;
    for (const p of pts) {
      if (p[1] == null) { pen = false; continue; }
      d += (pen ? 'L' : 'M') + X(p[0]) + ' ' + Y(p[1]); pen = true;
    }
    return d;
  };

  let s = `<svg viewBox="0 0 ${W} ${H}" width="${W}" height="${H}" role="img" aria-label="${spec.label}">`;
  for (const b of spec.bands || []) {         // the drying phases, as shaded stripes
    const xa = +X(b.from), xb = +X(b.to);
    if (b.fill) s += `<rect x="${xa}" y="${T}" width="${Math.max(0, xb - xa)}" height="${H - T - B}" fill="${b.fill}" opacity="${b.opacity || .6}"/>`;
    if (xb - xa > 46) s += `<text x="${xa + 4}" y="${T - 8}">${b.label}</text>`;
  }
  for (let v = y0; v <= y1 + 1e-9; v += ystep) {   // horizontal grid with its values
    s += `<line x1="${L}" x2="${W - R}" y1="${Y(v)}" y2="${Y(v)}" stroke="var(--line)"/>` +
         `<text x="${L - 8}" y="${+Y(v) + 4}" text-anchor="end">${+v.toFixed(1)}${spec.unit || ''}</text>`;
  }
  const ts = timeStep(x1);
  for (let v = 0; v <= x1 + 1e-9; v += ts) {
    const lab = ts >= 24 ? 'day ' + v / 24 : v + ' h';
    s += `<text x="${X(v)}" y="${H - 6}" text-anchor="middle">${lab}</text>`;
  }
  for (const a of spec.areas || []) {         // filled areas: under a line, or between two (a band)
    let segs = [], cur = [];
    for (const p of a.pts) { if (p[1] == null || p[2] == null) { if (cur.length) segs.push(cur); cur = []; } else cur.push(p); }
    if (cur.length) segs.push(cur);
    for (const g of segs) {
      const top = g.map(p => X(p[0]) + ' ' + Y(p[2])).join('L');
      const bot = g.slice().reverse().map(p => X(p[0]) + ' ' + Y(p[1])).join('L');
      s += `<path d="M${top}L${bot}Z" fill="${a.fill}" fill-opacity="${a.opacity || .12}"/>`;
    }
  }
  for (const h of spec.hlines || []) {        // dashed reference lines with a label
    s += `<line x1="${L}" x2="${W - R}" y1="${Y(h.y)}" y2="${Y(h.y)}" stroke="${h.colour || 'var(--muted)'}" stroke-dasharray="4 4"/>`;
    if (h.label) s += `<text class="tl" x="${L + 6}" y="${+Y(h.y) - 6}">${h.label}</text>`;
  }
  for (const l of spec.lines || []) {
    s += `<path d="${path(l.pts)}" fill="none" stroke="${l.colour}" stroke-width="${l.width || 2}" ` +
         `stroke-linecap="round" stroke-linejoin="round"${l.dash ? ` stroke-dasharray="${l.dash}"` : ''}${l.opacity ? ` opacity="${l.opacity}"` : ''}/>`;
  }
  for (const m of spec.marks || []) {         // dots with a label (now, done)
    s += `<circle cx="${X(m.x)}" cy="${Y(m.y)}" r="5" fill="${m.colour || 'var(--meat)'}" stroke="var(--surface)" stroke-width="2"/>`;
    if (m.label) {
      const right = +X(m.x) > W * 0.7;
      s += `<text class="tl" x="${+X(m.x) + (right ? -9 : 9)}" y="${+Y(m.y) + (m.below ? 18 : -9)}" text-anchor="${right ? 'end' : 'start'}">${m.label}</text>`;
    }
  }
  box.innerHTML = s + '</svg>';
}

function drawCharts() {
  if (!rows.length) {
    for (const id of ['cLoss', 'cTemp', 'cRh', 'cOut']) $(id).innerHTML = '<p class="chart-cap" style="padding:30px 6px">No batch data yet.</p>';
    return;
  }
  const end = rows[rows.length - 1].h;
  const runs = phaseRuns();
  // Stripe colour by phase: surface and finishing lightly shaded, drying plain,
  // door-open and fault stretches tinted so they stand out.
  const STRIPE = {'DRYING 1': ['var(--bg)', .6], 'FINISHING': ['var(--bg)', .6], 'DONE': ['var(--ok)', .12],
                  'PAUSED': ['var(--heat)', .25], 'FAULT': ['var(--fault)', .25]};
  const bands = runs.map(r => ({from: r.from, to: r.to, label: SHORT[r.phase] || r.phase,
                                fill: (STRIPE[r.phase] || [])[0], opacity: (STRIPE[r.phase] || [])[1]}));
  const target = now ? now.targetPct : null;
  const npts = Math.max(200, Math.round($('cLoss').clientWidth));

  // ---- progress: weight lost ----
  const loss = thin(rows.map(r => [r.h, r.loss]), npts);
  const lossMax = Math.max(0, ...loss.filter(p => p[1] != null).map(p => p[1]));
  let x1 = end;
  const lines = [{pts: loss, colour: 'var(--meat)', width: 2.5}];
  const marks = [];
  const last = [...rows].reverse().find(r => r.loss != null);
  if (fit && fit.etaH > 0 && now.phase !== 'DONE') {
    x1 = fit.lastH + fit.etaH;
    lines.push({pts: [[fit.lastH, fit.lastLoss], [x1, target]], colour: 'var(--meat)', width: 2, dash: '5 5', opacity: .55});
    marks.push({x: x1, y: target, label: 'done ≈ ' + clock(fit.etaH / (now.speed || 1))});
  }
  if (last) marks.push({x: last.h, y: last.loss, label: `now ${last.loss.toFixed(1)} %`, below: true});
  const hlines = [];
  if (target) {
    hlines.push({y: target, label: `${cap(now.profile)} target ${target} %`});
    if (now.drying2GoalPct) hlines.push({y: target * now.drying2GoalPct / 100, label: `drying ends ${(target * now.drying2GoalPct / 100).toFixed(1)} %`, colour: 'var(--line)'});
  }
  drawChart('cLoss', {h: 280, x1, y0: 0, y1: Math.max(lossMax, target || 0) + 6, unit: '%', label: 'Weight lost over the batch',
                      bands, areas: [{pts: loss.map(p => [p[0], p[1] == null ? null : 0, p[1]]), fill: 'var(--meat)', opacity: .10}],
                      lines, hlines, marks});

  // ---- climate: temperature with its aim, humidity with its band ----
  const recipe = {};
  for (const p of (now && now.recipe) || []) recipe[p.phase] = p;
  const aimOf = r => recipe[r.phase] ? recipe[r.phase].tempC : null;   // null outside the drying phases: a gap
  const temp = thin(rows.map(r => [r.h, r.t]), npts);
  const aim  = thin(rows.map(r => [r.h, aimOf(r)]), npts);
  const tv = temp.filter(p => p[1] != null).map(p => p[1]).concat(aim.filter(p => p[1] != null).map(p => p[1]));
  if (!tv.length) tv.push(20, 30);              // no readings at all (sensor missing): a sensible empty scale
  const tHi = Math.max(...tv);
  drawChart('cTemp', {h: 230, x1: end, y0: Math.min(...tv) - 1, y1: Math.max(tHi, 0) + 1, unit: '°', label: 'Air temperature and its aim',
                      bands, lines: [{pts: temp, colour: 'var(--heat)'}, {pts: aim, colour: 'var(--ink)', width: 1.5, dash: '5 5', opacity: .7}],
                      hlines: tHi > 31 ? [{y: 35, label: '35 °C ceiling', colour: 'var(--fault)'}] : []});

  const rh = thin(rows.map(r => [r.h, r.rh]), npts);
  const band = thin(rows.map(r => recipe[r.phase] ? [r.h, recipe[r.phase].rhLow, recipe[r.phase].rhHigh] : [r.h, null, null]), npts);
  const rv = rh.filter(p => p[1] != null).map(p => p[1]).concat(band.filter(p => p[1] != null).flatMap(p => [p[1], p[2]]));
  if (!rv.length) rv.push(40, 60);
  drawChart('cRh', {h: 230, x1: end, y0: Math.min(...rv) - 2, y1: Math.max(...rv) + 2, unit: '%', label: 'Humidity and its band',
                    bands, areas: [{pts: band, fill: 'var(--cool)', opacity: .14}], lines: [{pts: rh, colour: 'var(--cool)'}]});

  // ---- what the box did about it ----
  drawChart('cOut', {h: 190, x1: end, y0: 0, y1: 100, unit: '%', label: 'Heater and fan output',
                     bands, lines: [{pts: thin(rows.map(r => [r.h, r.heat]), npts), colour: 'var(--heat)', width: 1.5},
                                    {pts: thin(rows.map(r => [r.h, r.fan]), npts), colour: 'var(--cool)', width: 1.5}]});
}

// ===================== the phase cards =====================
function drawPhases() {
  if (!now) return;
  const recipe = {};
  for (const p of now.recipe || []) recipe[p.phase] = p;
  const runs = phaseRuns(), ran = {};
  for (const r of runs) ran[r.phase] = (ran[r.phase] || 0) + (r.to - r.from);
  const order = ['DRYING 1', 'DRYING 2', 'FINISHING', 'DONE'];
  const at = order.indexOf(now.dryingPhase);
  const until = {'DRYING 1': `${now.drying1Hours} h`,
                 'DRYING 2': `${(now.targetPct * now.drying2GoalPct / 100).toFixed(1)} % lost`,
                 'FINISHING': `${now.targetPct} % lost`};
  $('phases').innerHTML = order.map((p, i) => {
    const r = recipe[p];
    const state = i === at ? 'cur' : (at > i ? 'past' : '');
    const time = i === at ? (p === 'DONE' ? 'now' : `${duration(ran[p] || 0)} so far`)
               : at > i ? `took ${duration(ran[p] || 0)}` : 'next';
    const rowsHtml = r
      ? `<dt>Air</dt><dd>${r.tempC} °C</dd><dt>Humidity</dt><dd>${r.rhLow}–${r.rhHigh} %</dd>` +
        `<dt>Fan</dt><dd>${r.fanMin}–${r.fanMax} %</dd><dt>Until</dt><dd>${until[p]}</dd>`
      : `<dt>Heater</dt><dd>off</dd><dt>Fan</dt><dd>low, keeps air moving</dd><dt>You</dt><dd>get a message</dd>`;
    return `<div class="ph ${state}"><div class="k">Phase ${i + 1} · ${time}</div><h3>${NAME[p]}</h3><dl>${rowsHtml}</dl></div>`;
  }).join('');
}

// ===================== events and files =====================
// A note holds event words (lower case: start, change ...) and then the active
// warnings (UPPER_CASE), and the warnings repeat on every minute's row. So the
// events are: every event word, plus each warning the moment it comes on or off.
function listEvents() {
  const ev = [];
  let before = new Set();
  for (const r of rows) {
    const words = r.note.split(' ').filter(w => w);
    const warns = new Set(words.filter(w => /^[A-Z_]+$/.test(w)));
    const said  = words.filter(w => !warns.has(w));
    if (said.length) ev.push([r.h, r.phase, said.join(' ')]);
    for (const w of warns)  if (!before.has(w)) ev.push([r.h, r.phase, w + ' on']);
    for (const w of before) if (!warns.has(w))  ev.push([r.h, r.phase, w + ' off']);
    before = warns;
  }
  $('events').innerHTML = ev.slice(-30).reverse()
      .map(([h, p, what]) => `<tr><th>${h.toFixed(1)} h</th><td>${what} <span style="color:var(--muted)">· ${NAME[p] || p}</span></td></tr>`).join('') ||
      '<tr><td style="color:var(--muted)">Nothing yet.</td></tr>';
}

async function listFiles() {
  try {
    const files = await (await fetch('/api/files', {cache: 'no-store'})).json();
    files.sort((a, b) => b.name.localeCompare(a.name));
    $('files').innerHTML = files.map(f =>
      `<tr><th>${(f.size / 1024).toFixed(0)} KB</th><td><a href="/log?file=${f.name}&download=1">${f.name}</a></td></tr>`).join('') ||
      '<tr><td style="color:var(--muted)">No logs yet.</td></tr>';
  } catch (e) {}
}

// ===================== start =====================
poll();
setInterval(poll, 2000);
listFiles();
let resizeTimer;
window.addEventListener('resize', () => { clearTimeout(resizeTimer); resizeTimer = setTimeout(drawCharts, 150); });
</script></body></html>
)HTML";
