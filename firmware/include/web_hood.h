// web_hood.h - the "Under the hood" page at http://biltong.local/hood (v1.1.0).
//
// Four parts, all in the Droog look (web_css.h):
//   Controls  AUTO / MANUAL, heater and fan sliders, the door switch
//             -> POST /api/control. loop() carries them out; the interlocks,
//             the heater's time limits and the 1 h MANUAL time-out still apply.
//   Live      every technical detail the box is working with, every 2 s
//             -> GET /api/tech
//   Firmware  asks GitHub for the newest release, and the box to install it
//             -> api.github.com (from the browser), POST /api/ota (v1.2.0)
//   Settings  the tunable numbers, each checked against its range on the box
//             -> GET /api/settings, POST /api/set, POST /api/settings/reset
//
// The remote copy (docs/remote/hood.html, made by tools/build_remote.py) is
// this same page; its remote.js carries these requests over the cloud, with the PIN.
//
// Like the dashboard, all the drawing happens in the browser.

#pragma once

constexpr const char HOOD_PAGE[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Droog &middot; under the hood</title>
<link rel="preconnect" href="https://fonts.googleapis.com"><link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link rel="stylesheet" media="print" onload="this.media='all'"
      href="https://fonts.googleapis.com/css2?family=Big+Shoulders+Display:wght@600;800;900&family=Instrument+Sans:wght@400;500;600&family=JetBrains+Mono:wght@400;500&display=swap">
<link rel="stylesheet" href="/droog.css"></head><body>
<div class="wrap">
  <header class="top">
    <a class="brand" href="/" style="color:inherit;text-decoration:none">Droog<span>.</span></a>
    <a class="tag" href="/" style="text-decoration:none"><i class="dot" id="dot"></i>&larr; dashboard</a>
  </header>

  <div style="padding-block:24px 48px">
    <p class="eyebrow">Under the hood</p>
    <h1 style="margin-top:14px">Every <em>number</em>.</h1>
    <p class="lede" style="margin-top:20px;font-size:18px">Everything the box is working with, live. The controls and settings
      below change the box straight away, and settings are saved. The safety layers &mdash; the 35&nbsp;&deg;C ceiling, the interlocks,
      the heater's time limits and the watchdog &mdash; can't be switched off from here.</p>
  </div>

  <section>
    <p class="eyebrow">Controls</p>
    <h2 style="margin-top:10px">Drive it <em>by hand</em></h2>
    <div class="grid2">
      <div class="card"><h3>Mode</h3>
        <div class="btns"><button class="btn" id="bAuto">Auto</button><button class="btn" id="bManual">Manual</button></div>
        <p class="msg" id="modeNote"></p></div>
      <div class="card"><h3>Heater</h3>
        <div class="slider-val"><span id="hVal">0</span>&nbsp;%</div>
        <input type="range" id="hSlider" min="0" max="100" step="5" value="0">
        <div class="btns"><button class="btn" id="hSet">Set heater</button><button class="btn" id="hOff">Off</button></div>
        <p class="msg" id="hNote"></p></div>
      <div class="card"><h3>Fan</h3>
        <div class="slider-val"><span id="fVal">0</span>&nbsp;%</div>
        <input type="range" id="fSlider" min="0" max="100" step="5" value="0">
        <div class="btns"><button class="btn" id="fSet">Set fan</button></div>
        <p class="msg" id="fNote"></p></div>
      <div class="card"><h3>Door switch</h3>
        <div class="btns"><button class="btn" id="dOn">On</button><button class="btn" id="dOff">Off</button></div>
        <p class="msg" id="dNote"></p></div>
    </div>
    <p class="msg" id="ctrlMsg"></p>
  </section>

  <section>
    <p class="eyebrow">Live</p>
    <h2 style="margin-top:10px">What it's <em>thinking</em></h2>
    <div class="grid2" id="live"><p class="lede">Waiting for the box&hellip;</p></div>
  </section>

  <section>
    <p class="eyebrow">Firmware</p>
    <h2 style="margin-top:10px">Keep it <em>current</em></h2>
    <div class="grid2">
      <div class="card"><h3>Update</h3>
        <table class="kv" id="fwTable"></table>
        <div class="meter" id="fwMeter" style="display:none"><span id="fwBar"></span></div>
        <div class="btns"><button class="btn" id="fwCheck">Check GitHub</button><button class="btn" id="fwInstall" disabled>Install</button></div>
        <p class="msg" id="fwMsg"></p></div>
      <div class="card"><h3>How it stays safe</h3>
        <p class="msg">The box downloads only this project's own GitHub releases, over HTTPS, into its spare firmware slot,
          and checks the whole file before switching to it. The heater is held off while it downloads; after the restart
          the batch carries on where it was. The new version runs <b>on trial</b>: if it crashes, freezes or can't get
          online within 10 minutes, the box goes back to the old one by itself.</p></div>
    </div>
  </section>

  <section>
    <p class="eyebrow">Settings</p>
    <h2 style="margin-top:10px">Tune <em>it</em></h2>
    <p class="lede" style="margin-top:18px">Each value is checked against its range on the box, saved in flash (it survives
      a power cut) and logged on the Serial monitor. A changed field turns amber until you save it.</p>
    <div class="grid2" id="settings"></div>
    <div class="btns" style="margin-top:22px"><button class="btn warn" id="resetAll">Reset all to defaults</button></div>
    <p class="msg" id="setMsg"></p>
  </section>

  <footer>
    <div class="brand">Droog<span>.</span></div>
    <p><a href="/">&larr; Back to the dashboard</a><br><span class="num" id="ver">Droog</span></p>
  </footer>
</div>

<script>
// ===================== helpers =====================
const $ = id => document.getElementById(id);
const f = (v, dp, unit) => v == null ? '—' : (+v).toFixed(dp) + (unit || '');
const pill = (text, cls) => `<span class="pill ${cls || ''}">${text}</span>`;
const meter = (used, max) => `<div class="meter"><span style="width:${max ? Math.min(100, used / max * 100) : 0}%"></span></div>`;
function dur(s) {
  const d = Math.floor(s / 86400), h = Math.floor(s % 86400 / 3600), m = Math.floor(s % 3600 / 60);
  return d ? `${d} d ${h} h` : h ? `${h} h ${m} min` : `${m} min`;
}
function say(id, text, good) {
  $(id).textContent = text;
  $(id).className = 'msg' + (good === true ? ' good' : good === false ? ' bad' : '');
}
// POST a form to the box. Throws with the box's reason if it says no.
async function post(url, data) {
  const r = await fetch(url, {method: 'POST', body: new URLSearchParams(data)});
  let j = {};
  try { j = await r.json(); } catch (e) {}
  if (!r.ok || j.ok === false) throw new Error(j.error || 'HTTP ' + r.status);
}

let tech = null;
let settings = [];
const touched = {h: false, f: false};   // a slider you've moved isn't overwritten by the live value

// ===================== controls =====================
async function control(data, done) {
  try {
    await post('/api/control', data);
    say('ctrlMsg', done, true);
    setTimeout(poll, 500);                 // loop() needs a moment to carry it out
  } catch (e) {
    say('ctrlMsg', 'Not done: ' + e.message, false);
  }
}
$('bAuto').onclick   = () => control({cmd: 'auto'},   'AUTO: the brain drives the heater and fan again.');
$('bManual').onclick = () => control({cmd: 'manual'}, 'MANUAL: the sliders drive the heater and fan.');
$('hSlider').oninput = () => { touched.h = true; $('hVal').textContent = $('hSlider').value; };
$('fSlider').oninput = () => { touched.f = true; $('fVal').textContent = $('fSlider').value; };
$('hSet').onclick = () => { touched.h = false; control({cmd: 'heater', value: $('hSlider').value}, `Heater set to ${$('hSlider').value} % (MANUAL).`); };
$('hOff').onclick = () => { $('hSlider').value = 0; $('hVal').textContent = 0; touched.h = false; control({cmd: 'heater', value: 0}, 'Heater off (MANUAL).'); };
$('fSet').onclick = () => { touched.f = false; control({cmd: 'fan', value: $('fSlider').value}, `Fan set to ${$('fSlider').value} % (MANUAL).`); };
$('dOn').onclick  = () => control({cmd: 'door', value: 1}, 'Door switch ON: opening the door pauses the batch.');
$('dOff').onclick = () => control({cmd: 'door', value: 0}, 'Door switch OFF: the door is ignored.');

// ===================== live: every 2 s =====================
async function poll() {
  if (document.hidden) return;
  try {
    tech = await (await fetch('/api/tech', {cache: 'no-store'})).json();
    $('dot').className = 'dot live';
    render();
  } catch (e) {
    $('dot').className = 'dot lost';
  }
}

function render() {
  const t = tech;
  const test = t.mode === 'TEST';
  for (const id of ['bAuto', 'bManual', 'hSet', 'hOff', 'fSet']) $(id).disabled = test;
  $('bAuto').classList.toggle('on', t.mode === 'AUTO');
  $('bManual').classList.toggle('on', t.mode === 'MANUAL');
  $('modeNote').textContent = test ? 'A test is running: it drives the heater and fan, so these are locked.'
                            : t.mode === 'MANUAL' ? 'You drive. During a batch it goes back to AUTO 1 h after the last change.'
                            : 'The brain is in charge.';
  if (!touched.h) { $('hSlider').value = t.heaterAsked; $('hVal').textContent = t.heaterAsked; }
  if (!touched.f) { $('fSlider').value = t.fanPct;      $('fVal').textContent = t.fanPct; }
  $('hNote').textContent = `Giving ${t.heaterApplied} % now · limit ${t.heaterLimit} %` + (t.heaterBlock ? ` · blocked: ${t.heaterBlock}` : '');
  $('fNote').textContent = `${t.fanRpm} rpm` + (t.fanStalled ? ' · STALLED' : '') + (t.dryCapOn ? ` · dry cap ${t.dryCapPct} %` : '');
  $('dOn').classList.toggle('on', t.doorSwitchOn);
  $('dOff').classList.toggle('on', !t.doorSwitchOn);
  $('dNote').textContent = `Door ${t.doorShut ? 'shut' : 'open'}` + (t.doorSwitchOn ? '' : ' (ignored while the switch is off)');

  const card = (title, rows) => `<div class="card"><h3>${title}</h3><table class="kv">` +
      rows.map(([k, v]) => `<tr><th>${k}</th><td>${v}</td></tr>`).join('') + '</table></div>';
  const waiting = ['ZEROING', 'WEIGHING', 'ZERO STUCK', 'WEIGH STUCK'].includes(t.startStep);

  $('live').innerHTML = [
    card('Batch', [
      ['Phase', t.phase + (t.dryingPhase !== t.phase && t.dryingPhase !== 'READY' ? ` <small>(in ${t.dryingPhase})</small>` : '')],
      ['Profile', `${t.profile} · lose ${t.targetPct} %`],
      ['Batch time', f(t.batchHours, 2, ' h') + (t.speed > 1 ? ` (x${t.speed})` : '')],
      ['This phase', f(t.phaseHours, 2, ' h')],
      ['Mode', t.mode],
      ['Fault', t.fault ? pill('FAULT ' + t.fault, 'bad') : pill('none', 'ok')],
      ['Warnings', t.warnings.length ? t.warnings.map(w => pill(w, 'warn')).join(' ') : pill('none', 'ok')],
      ['Start step', t.startStep + (t.startPrompt ? `<br><small>${t.startPrompt}</small>` : '')],
      ...(waiting ? [['Still check', `${t.stillBlocks} of 3 blocks · spread ${f(t.stillSpread, 1, ' g')} · ${t.stillWaitS} s`]] : []),
      ['Door', `${t.doorShut ? 'shut' : 'OPEN'} · switch ${t.doorSwitchOn ? 'on' : 'off'}`],
    ]),
    card('Climate and the PI loop', [
      ['Air now', f(t.tempC, 2, ' °C') + ' · ' + f(t.rh, 1, ' %RH')],
      ['Sensor', pill(t.sensor, t.sensor === 'OK' ? 'ok' : 'bad')],
      ['Aim', f(t.aimC, 1, ' °C')],
      ['10 s average', f(t.avgTempC, 2, ' °C')],
      ['Error (aim − air)', f(t.piError, 2, ' °C')],
      ['P term', f(t.piP, 1, ' %')],
      ['I term', f(t.piI, 1, ' %')],
      ['Output', f(t.piOut, 1, ' %') + ` <small>ceiling ${f(t.piCeiling, 0, ' %')}</small>`],
      ['Gains', `Kp ${f(t.piKp, 1)} · Ti ${f(t.piTiS == null ? null : t.piTiS / 60, 1, ' min')}`],
    ]),
    card('Heater', [
      ['Asked / after limits / giving', `${t.heaterAsked} / ${t.heaterEffective} / ${t.heaterApplied} %`],
      ['Pin right now', t.heaterPinOn ? pill('on', 'warn') : 'off'],
      ['Limit now', t.heaterLimit + ' %'],
      ['Blocked by', t.heaterBlock || 'nothing'],
      ['Above 80 % used', `${f(t.topUsedS / 60, 1)} of ${f(t.topMaxS / 60, 0)} min` + (t.topHeld ? ' ' + pill('held', 'warn') : '') + meter(t.topUsedS, t.topMaxS)],
      ['Above 60 % used', `${f(t.highUsedS / 60, 1)} of ${f(t.highMaxS / 60, 0)} min` + (t.highHeld ? ' ' + pill('held', 'warn') : '') + meter(t.highUsedS, t.highMaxS)],
    ]),
    card('Fan and the humidity controller', [
      ['Fan', `${t.fanPct} % · ${t.fanRpm} rpm <small>raw ${t.fanRawRpm}</small>` + (t.fanStalled ? ' ' + pill('stalled', 'bad') : '')],
      ['Range', `${t.fanMin}–${t.fanMax} %` + (t.dryCapOn ? ' ' + pill('dry cap ' + t.dryCapPct + ' %', 'warn') : '')],
      ['Band', t.rhLow == null ? '—' : `${t.rhLow}–${t.rhHigh} %RH`],
      ['2 min average', f(t.avgRh, 1, ' %RH')],
      ['Trend', t.rhTrend == null ? '—' : (t.rhTrend > 0 ? '+' : '') + t.rhTrend.toFixed(1) + ' %RH since the last decision'],
      ['Next steps', `up ${t.fanUpStep} % · down ${t.fanDownStep} %`],
      ['Last decision', t.fanDecision],
    ]),
    card('Scale and weighing', [
      ['Status', pill(t.scaleStatus, t.scaleStatus === 'OK' ? 'ok' : 'bad') + (t.scaleCalibrated ? '' : ' ' + pill('not calibrated', 'warn'))],
      ['Weight now', f(t.nowG, 1, ' g')],
      ['Raw / zero', `${t.scaleRaw} / ${t.scaleZero}`],
      ['Grams per count', f(t.gramsPerCount, 6)],
      ['Start weight', f(t.startG, 1, ' g') + (t.startTempC != null ? ` <small>at ${f(t.startTempC, 1, ' °C')}</small>` : '')],
      ['Lost', f(t.lossPct, 2, ' %')],
      ['Integrity', t.integrityPts == null ? '—' : `±${t.integrityPts.toFixed(2)} points · grade ${t.grade}`],
      ['Phase ends by', t.byWeight ? 'weight' : 'time'],
    ]),
    card('System', [
      ['Firmware', 'v' + t.version],
      ['Built', t.built],
      ['Chip', `${t.chip} rev ${t.chipRev} · ${t.cpuMHz} MHz`],
      ['Flash / PSRAM', `${t.flashMB} MB / ${t.psramKB} KB`],
      ['Free memory', `${t.heapKB} KB <small>lowest ${t.heapMinKB} KB</small>`],
      ['Running for', dur(t.uptimeS)],
      ['Last restart', t.restart],
    ]),
    card('Remote', [
      ['Cloud link', pill(t.cloud, t.cloud === 'connected' ? 'ok' : t.cloud === 'off' ? '' : 'warn') +
                     (t.cloudError ? `<br><small>last problem: ${t.cloudError}</small>` : '')],
      ['Messages', `${t.cloudSent} sent · ${t.cloudGot} received`],
      ['Remote page open', t.cloudWatched ? 'yes' : 'no'],
      ['Hood PIN', t.pinSet ? pill('set', 'ok') : pill('not set: remote hood locked', 'warn')],
    ]),
    card('Wi-Fi, phone and storage', [
      ['IP address', t.ip],
      ['Signal', `${t.rssi} dBm · channel ${t.channel}`],
      ['Phone messages', t.phoneOn ? `${t.phoneSent} sent · ${t.phoneFailed} gave up · ${t.phoneDropped} dropped · ${t.phoneWaiting} waiting` : 'off (no topic in secrets.h)'],
      ['Last phone result', t.phoneOn ? String(t.phoneLast) : '—'],
      ['Log storage', `${t.fsUsedKB} of ${t.fsTotalKB} KB` + meter(t.fsUsedKB, t.fsTotalKB)],
      ['Current log', t.batchNo ? `batch_${String(t.batchNo).padStart(4, '0')}.csv` : '—'],
    ]),
  ].join('');
  $('ver').textContent = 'Droog v' + t.version;
  drawFirmware();
  if (!checkedGitHub) { checkedGitHub = true; checkGitHub(); }   // once, when the page opens
}

// ===================== firmware: GitHub releases =====================
// The BROWSER asks GitHub what the newest release is (GitHub allows that from
// any page). The box is only asked to install it, by its name.
let latest = null, checkedGitHub = false;

// Is version a newer than b? Number by number: 1.2.10 is newer than 1.2.9.
function newer(a, b) {
  const x = a.split('.').map(Number), y = b.split('.').map(Number);
  for (let i = 0; i < 3; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) > (y[i] || 0);
  return false;
}

async function checkGitHub() {
  if (!tech) return;
  say('fwMsg', 'Asking GitHub…');
  try {
    const r = await fetch(`https://api.github.com/repos/${tech.otaRepo}/releases/latest`, {cache: 'no-store'});
    if (r.status === 404) { latest = null; say('fwMsg', 'No releases on GitHub yet.'); drawFirmware(); return; }
    if (!r.ok) throw new Error('HTTP ' + r.status);
    const j = await r.json();
    const bin = (j.assets || []).find(a => a.name === 'firmware.bin');
    latest = {tag: j.tag_name, date: j.published_at, url: j.html_url, hasBin: !!bin};
    say('fwMsg', bin ? '' : `${j.tag_name} has no firmware.bin yet - the GitHub Action may still be building it.`);
  } catch (e) { say('fwMsg', 'Could not reach GitHub: ' + e.message, false); }
  drawFirmware();
}

function drawFirmware() {
  const t = tech;
  if (!t) return;
  const rows = [['This box', 'v' + t.version + (t.updateTrial ? ' ' + pill('on trial', 'warn') : '')]];
  if (latest) rows.push(['Newest on GitHub', `<a href="${latest.url}" target="_blank" rel="noopener">${latest.tag}</a>` +
                         ` <small>${new Date(latest.date).toLocaleDateString()}</small>`]);
  rows.push(['Status', (t.updateTag && t.update !== 'idle' ? t.updateTag + ': ' : '') + t.update +
             (t.update === 'downloading' ? ` ${t.updatePct} %` : '') +
             (t.updateError ? `<br><small>${t.updateError}${t.updateCode ? ' (' + t.updateCode + ')' : ''}</small>` : '')]);
  $('fwTable').innerHTML = rows.map(([k, v]) => `<tr><th>${k}</th><td>${v}</td></tr>`).join('');

  const busy = t.update === 'downloading' || t.update.startsWith('installed');
  const can = !!latest && latest.hasBin && newer(latest.tag.replace(/^v/, ''), t.version) && !busy && !t.updateTrial;
  $('fwInstall').disabled = !can;
  $('fwInstall').textContent = can ? 'Install ' + latest.tag : 'Install';
  $('fwMeter').style.display = t.update === 'downloading' ? 'block' : 'none';
  $('fwBar').style.width = t.updatePct + '%';
}

$('fwCheck').onclick = checkGitHub;
$('fwInstall').onclick = async () => {
  if (!latest || !confirm(`Install ${latest.tag}?\n\nThe heater pauses while it downloads (about a minute), then the box ` +
                          `restarts and the batch carries on. If the new version doesn't run properly, the box goes back ` +
                          `to v${tech.version} by itself.`)) return;
  try {
    await post('/api/ota', {tag: latest.tag});
    say('fwMsg', `Installing ${latest.tag}…`, true);
    setTimeout(poll, 500);
  } catch (e) { say('fwMsg', 'Not started: ' + e.message, false); }
};

// ===================== settings =====================
async function loadSettings() {
  try {
    settings = await (await fetch('/api/settings', {cache: 'no-store'})).json();
    drawSettings();
  } catch (e) { say('setMsg', 'Could not load the settings.', false); }
}

function drawSettings() {
  const groups = [...new Set(settings.map(s => s.group))];
  $('settings').innerHTML = groups.map(g => `<div class="card"><h3>${g}</h3>` +
    settings.filter(s => s.group === g).map(s => `
      <div class="set-row">
        <label for="s_${s.key}">${s.label}<small>default ${s.def.toFixed(s.dp)} · ${s.min}–${s.max}</small></label>
        <span><input id="s_${s.key}" type="number" inputmode="decimal" min="${s.min}" max="${s.max}" step="${s.step}"
               value="${s.value.toFixed(s.dp)}" data-key="${s.key}" data-was="${s.value.toFixed(s.dp)}"></span>
        <span class="unit">${s.unit}</span>
        <button class="btn" data-save="${s.key}">Save</button>
        <div class="set-err" id="e_${s.key}"></div>
      </div>`).join('') + '</div>').join('');

  for (const input of document.querySelectorAll('[data-key]')) {
    input.oninput = () => { input.classList.toggle('changed', input.value !== input.dataset.was); input.classList.remove('bad'); $('e_' + input.dataset.key).textContent = ''; };
  }
  for (const b of document.querySelectorAll('[data-save]')) b.onclick = () => save(b.dataset.save);
}

async function save(key) {
  const s = settings.find(x => x.key === key), input = $('s_' + key), err = $('e_' + key);
  const v = parseFloat(input.value);
  if (isNaN(v) || v < s.min || v > s.max) {            // the box checks too; this just answers faster
    input.classList.add('bad');
    err.textContent = `Enter a number from ${s.min} to ${s.max}.`;
    return;
  }
  try {
    await post('/api/set', {key, value: v});
    say('setMsg', `Saved: ${s.group} — ${s.label} = ${v} ${s.unit}`, true);
    setTimeout(loadSettings, 600);
  } catch (e) {
    input.classList.add('bad');
    err.textContent = 'Not saved: ' + e.message;
  }
}

$('resetAll').onclick = async () => {
  if (!confirm('Put every setting back to its default?')) return;
  try {
    await post('/api/settings/reset', {});
    say('setMsg', 'Every setting is back to its default.', true);
    setTimeout(loadSettings, 600);
  } catch (e) { say('setMsg', 'Not done: ' + e.message, false); }
};

// ===================== start =====================
poll();
setInterval(poll, 2000);
loadSettings();
// Refresh the settings now and then - but never over a field you're editing.
setInterval(() => { if (!document.querySelector('.changed')) loadSettings(); }, 30000);
</script></body></html>
)HTML";
