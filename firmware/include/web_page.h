// web_page.h - the dashboard page itself (step 15). One raw string holding:
//   HTML        the layout: front panel, progress chart, climate charts, phases, logs
//   CSS         the looks: in web_css.h (served at /droog.css), the Droog brand from marketing/droog.html,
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
<link rel="stylesheet" href="/droog.css"></head><body>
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
    <p class="chart-cap" id="lossCap">The shaded bands are the drying phases. The dashed forecast is the box's drying curve: the weight heads for a floor set by the air, so drying slows as it goes. It needs about a day of data, and it's a forecast, not a promise.</p>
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
    <p>Live from your biltong box. Readings every 2 s, charts every 2 min.<br>
       <a href="/hood">Under the hood &rarr;</a> controls, settings and every technical detail.<br>
       <span class="num" id="ver">Droog</span></p>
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
  // How long to go: the box's drying curve (v1.2.0) once it has one, else the
  // straight line through the last 6 h. Bench speed-up runs the batch clock fast.
  const curve = n.plateauPct != null && n.plateauTauH != null;
  const leftH = curve ? n.etaTargetH : (fit && fit.etaH > 0 ? fit.etaH : null);
  const realLeftH = leftH != null ? leftH / (n.speed || 1) : null;
  const outOfReach = curve && n.etaTargetH == null;   // the curve heads for less than the target

  $('tag').textContent = `${n.mode} · ${n.speed > 1 ? 'bench speed x' + n.speed : 'biltong.local'}`;
  if (n.version) $('ver').textContent = 'Droog v' + n.version;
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
  else lede = (n.aimC == null ? `Room temperature and ${n.rhLow}–${n.rhHigh} % humidity.`
                              : `Holding ${fmt(n.aimC, 1, ' °C')} and ${n.rhLow}–${n.rhHigh} % humidity.`) +
              (outOfReach ? ` In this air it's heading for about ${n.plateauPct.toFixed(0)} % lost (target ${n.targetPct} %): it finishes when drying stalls.`
               : realLeftH != null ? ` About ${duration(realLeftH)} to go: done around ${clock(realLeftH)}.` : '');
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
  $('barR').textContent = realLeftH != null ? 'done ≈ ' + clock(realLeftH)
                        : outOfReach ? `heading for ~${n.plateauPct.toFixed(0)} %` : (n.byWeight ? '' : 'on time');
  $('pNote').innerHTML =
      `<span>Heater <b>${n.heaterPct} %</b>${n.heaterBlocked ? ' (blocked: ' + n.heaterBlock + ')'
        : n.aimShift ? ` (aim ${n.aimShift > 0 ? '+' : ''}${n.aimShift.toFixed(1)} °C: ${n.aimShift > 0 ? 'too damp' : 'too dry'})` : ''}</span>` +
      `<span>Fan <b>${n.fanPct} %</b> ${n.fanRpm} rpm</span><span>Door <b>${n.door}</b></span><span>Wi-Fi <b>${n.rssi} dBm</b></span>`;

  // ---- faults and warnings ----
  let a = '';
  if (n.fault) a += `<div class="alert fault"><b>FAULT ${n.fault}</b>${n.faultText}.</div>`;
  for (const w of n.warnings) a += `<div class="alert${w.notice ? ' note' : ''}"><b>${w.name}</b>${w.text}</div>`;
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
    // Read the columns by NAME: v1.2.0 added some, and older logs don't have them.
    const lines = text.trim().split('\n');
    const head = lines[0].split(',');
    const at = name => head.indexOf(name);                    // -1 = not in this log
    const col = {s: at('batch_s'), phase: at('phase'), t: at('temp_c'), aim: at('aim_c'), rh: at('rh_pct'),
                 g: at('weight_g'), fan: at('fan_pct'), heat: at('heater_pct'), loss: at('loss_pct'), note: at('note')};
    rows = lines.slice(1).map(line => {
      const c = line.split(',');
      const num = i => (i < 0 || c[i] === undefined || c[i] === '') ? null : +c[i];   // empty cell -> null (a gap)
      return {h: +c[col.s] / 3600, phase: c[col.phase], t: num(col.t), aim: num(col.aim), rh: num(col.rh), g: num(col.g),
              fan: num(col.fan), heat: num(col.heat), loss: num(col.loss), note: c[col.note] || ''};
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
  const plateau = now && now.plateauPct != null && now.plateauTauH != null && last && now.phase !== 'DONE';
  if (plateau) {
    // The box's curve: loss heads for the plateau, exp(-t/tau) of the way left each hour.
    const p = now.plateauPct, tau = now.plateauTauH;
    const span = now.etaTargetH != null ? Math.max(now.etaTargetH, 1) : Math.min(2 * tau, 96);
    const pts = [];
    for (let i = 0; i <= 40; i++) {
      const dh = span * i / 40;
      pts.push([last.h + dh, p - (p - last.loss) * Math.exp(-dh / tau)]);
    }
    x1 = last.h + span;
    lines.push({pts, colour: 'var(--meat)', width: 2, dash: '5 5', opacity: .55});
    if (now.etaTargetH != null) marks.push({x: x1, y: target, label: 'done ≈ ' + clock(now.etaTargetH / (now.speed || 1))});
    else marks.push({x: x1, y: pts[pts.length - 1][1], label: `heading for ~${p.toFixed(0)} %`});
  } else if (fit && fit.etaH > 0 && now.phase !== 'DONE') {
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
  // The aim the box really used (v1.2.0 logs it, shift included); older logs: the recipe's.
  // null outside the drying phases, or when a phase doesn't heat: a gap.
  const aimOf = r => r.aim != null ? r.aim : (recipe[r.phase] && recipe[r.phase].tempC > 0 ? recipe[r.phase].tempC : null);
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
      ? `<dt>Air</dt><dd>${r.tempC > 0 ? (p === 'DRYING 1' ? 'at least ' : '') + r.tempC + ' °C' : 'room'}</dd><dt>Humidity</dt><dd>${r.rhLow}–${r.rhHigh} %</dd>` +
        `<dt>Fan</dt><dd>${r.fanMin}–${r.fanMax} %</dd><dt>Until</dt><dd>${until[p]}</dd>`
      : `<dt>Heater</dt><dd>off</dd><dt>Fan</dt><dd>low, keeps air moving</dd><dt>You</dt><dd>get a message</dd>`;
    return `<div class="ph ${state}"><div class="k">Phase ${i + 1} · ${time}</div><h3>${NAME[p]}</h3><dl>${rowsHtml}</dl></div>`;
  }).join('');
}

// ===================== events and files =====================
// A note holds event words (lower case: start, change ...) and then the active
// warnings (UPPER_CASE, always with an underscore - unlike MEDIUM in the start
// note), and the warnings repeat on every minute's row. So the
// events are: every event word, plus each warning the moment it comes on or off.
function listEvents() {
  const ev = [];
  let before = new Set();
  for (const r of rows) {
    const words = r.note.split(' ').filter(w => w);
    const warns = new Set(words.filter(w => /^[A-Z]+_[A-Z_]+$/.test(w)));
    const said  = words.filter(w => !warns.has(w));
    if (said.length) ev.push([r.h, r.phase, said.join(' ').replace(/_/g, ' ')]);   // meat_off -> meat off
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
