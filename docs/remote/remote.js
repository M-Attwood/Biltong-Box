// remote.js - the dashboard and Under the hood, from anywhere (Droog v1.2.0).
//
// The pages next to this file ARE the box's own pages, copied out of the
// firmware by firmware/tools/build_remote.py. At home they ask the box straight
// over the Wi-Fi: fetch('/api/now'). Here, this file steps in FIRST and answers
// those same fetch() calls through the MQTT broker instead (the topics are in
// firmware/include/cloud_link.h). The pages can't tell the difference.
//
//   /api/now          the latest readings the box published (the broker keeps a copy)
//   everything else   a request on droog/box1/req, answered on droog/box1/reply
//   Under the hood    the same, plus the PIN - which the BOX checks, not this page
//
// Kept in this browser: the broker login (only with "remember"), and the PIN
// only until the tab is closed.
'use strict';
(() => {
  const BOX = 'box1';
  const TOPIC = {status: `droog/${BOX}/status`, now: `droog/${BOX}/now`,
                 req: `droog/${BOX}/req`, reply: `droog/${BOX}/reply`};
  const HOOD = ['/api/tech', '/api/settings', '/api/control', '/api/set', '/api/settings/reset', '/api/ota'];
  const TIMEOUT_MS = 15000;
  const realFetch = window.fetch.bind(window);   // the browser's own, for GitHub and the fonts
  const utf8 = new TextDecoder();

  let client = null, connected = false, everConnected = false, brokerProblem = '';
  let boxOnline = null;            // null = not heard yet
  let latest = null;               // the box's latest /api/now: {text, json, at}
  let lastWatch = 0;
  let lastHeard = 0;               // when the box last answered anything (ms)
  let servedOffline = false;       // the last readings already shown while the box is offline
  const waiting = new Map();       // request id -> what to do with its answer
  const logs = {};                 // log file name -> the bytes we already have
  let readyWaiters = [];

  // ===================== small helpers =====================
  const $ = id => document.getElementById(id);
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const newId = () => Math.random().toString(36).slice(2, 10);

  // Storage can be refused (private windows): never let that break the page.
  const store = {
    get(area, key) { try { return JSON.parse(window[area].getItem(key)); } catch (e) { return null; } },
    set(area, key, v) { try { window[area].setItem(key, JSON.stringify(v)); } catch (e) {} },
    del(area, key) { try { window[area].removeItem(key); } catch (e) {} },
  };

  // Text from the box goes into the pages' HTML. Anyone with the broker login
  // could publish on the box's topics, so strip the characters that could turn
  // a value into HTML or script. Real values never contain them.
  const strip = s => s.replace(/[<>"`]/g, '');
  function clean(jsonText) {
    try { return JSON.stringify(JSON.parse(jsonText, (k, v) => typeof v === 'string' ? strip(v) : v)); }
    catch (e) { return '{}'; }
  }
  function join(parts) {
    const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0));
    let at = 0;
    for (const p of parts) { out.set(p, at); at += p.length; }
    return out;
  }
  const jsonResponse = (code, text) => new Response(text, {status: code, headers: {'Content-Type': 'application/json'}});

  // ===================== what this file adds to the page =====================
  document.body.insertAdjacentHTML('beforeend', `
    <div class="rm-bar"><i class="dot" id="rmDot"></i><span id="rmText">Starting…</span><button type="button" id="rmOut">Log out</button></div>
    <div class="rm-veil" id="rmLogin" hidden>
      <form class="rm-card" id="rmLoginForm" autocomplete="on">
        <p class="eyebrow">Droog · remote</p>
        <h2>Log in to your <em>box</em></h2>
        <p class="rm-note">The box talks to your HiveMQ Cloud broker. Log in to the same broker with the login you made for
          your browser, not the box's own.</p>
        <label>Broker address<input name="host" placeholder="xxxxxxxx.s1.eu.hivemq.cloud" autocapitalize="off" spellcheck="false" required></label>
        <label>User name<input name="user" autocomplete="username" autocapitalize="off" required></label>
        <label>Password<input name="pass" type="password" autocomplete="current-password" required></label>
        <label class="rm-check"><input type="checkbox" name="remember" checked> Remember on this device (your own devices only)</label>
        <button class="btn" type="submit">Connect</button>
        <p class="rm-err" id="rmLoginErr"></p>
      </form>
    </div>
    <div class="rm-veil" id="rmPin" hidden>
      <form class="rm-card" id="rmPinForm">
        <p class="eyebrow">Under the hood</p>
        <h2>Enter the <em>PIN</em></h2>
        <p class="rm-note">The controls, settings and updates change the box, so the box asks for its PIN.
          After a wrong PIN, wait 5 seconds before the next try.</p>
        <label>PIN<input name="pin" type="password" inputmode="numeric" autocomplete="off" required></label>
        <button class="btn" type="submit" id="rmPinGo">Unlock</button>
        <a href="./">&larr; Back to the dashboard</a>
        <p class="rm-err" id="rmPinErr"></p>
      </form>
    </div>`);

  // ===================== the status bar =====================
  function boxClock() {   // when the box was last heard from, in seconds since 1970
    const readings = latest ? (latest.json.time || latest.at / 1000) : 0;
    return Math.max(readings, lastHeard / 1000);
  }
  function ago(s) {
    if (s < 90) return Math.round(s) + ' s';
    if (s < 5400) return Math.round(s / 60) + ' min';
    if (s < 172800) return Math.round(s / 3600) + ' h';
    return Math.round(s / 86400) + ' days';
  }
  function showStatus() {
    let text, dot = '';
    if (!client)                 { text = 'Not logged in'; dot = 'lost'; }
    else if (!connected)         { text = brokerProblem || 'Connecting to the broker…'; dot = 'lost'; }
    else if (boxOnline === false) {
      text = 'Box OFFLINE' + (latest ? ` · last heard ${ago(Date.now() / 1000 - boxClock())} ago` : ''); dot = 'lost';
    } else if (!latest)          { text = 'Connected · waiting for the box…'; }
    else {
      const age = Date.now() / 1000 - boxClock();
      text = 'Box online · ' + (age < 8 ? 'live' : `heard ${ago(age)} ago`); dot = 'live';
    }
    $('rmText').textContent = text;
    $('rmDot').className = 'dot ' + dot;
  }
  setInterval(showStatus, 1000);

  // ===================== logging in to the broker =====================
  function askLogin(problem) {
    const old = store.get('localStorage', 'droog.login') || {};
    const f = $('rmLoginForm').elements;
    f.host.value = old.host || '';
    f.user.value = old.user || '';
    $('rmLoginErr').textContent = problem || '';
    $('rmLogin').hidden = false;
  }
  $('rmLoginForm').onsubmit = e => {
    e.preventDefault();
    const f = e.target.elements;
    const login = {host: f.host.value.trim(), user: f.user.value.trim(), pass: f.pass.value};
    store.del('localStorage', 'droog.login');
    store.set(f.remember.checked ? 'localStorage' : 'sessionStorage', 'droog.login', login);
    $('rmLogin').hidden = true;
    connect(login);
  };
  $('rmOut').onclick = () => {
    if (client) client.end(true);
    store.del('localStorage', 'droog.login');
    store.del('sessionStorage', 'droog.login');
    store.del('sessionStorage', 'droog.pin');
    location.reload();
  };

  function connect(login) {
    if (typeof mqtt === 'undefined') { brokerProblem = "Couldn't load the MQTT library - check the internet"; return; }
    if (client) client.end(true);
    // HiveMQ Cloud takes browsers on port 8884, over secure WebSockets.
    // A full address (ws://..., wss://...) is used as it is: handy for testing.
    const url = login.host.includes('://') ? login.host : `wss://${login.host}:8884/mqtt`;
    connected = false; everConnected = false; brokerProblem = '';
    client = mqtt.connect(url, {
      username: login.user, password: login.pass,
      clientId: 'droog-web-' + newId(),
      clean: true, reconnectPeriod: 5000, connectTimeout: 15000,
    });
    client.on('connect', () => {
      connected = everConnected = true;
      brokerProblem = '';
      client.subscribe([TOPIC.status, TOPIC.now, TOPIC.reply]);   // the broker sends its kept copies at once
      readyWaiters.splice(0).forEach(go => go());
      showStatus();
    });
    client.on('message', onMessage);
    client.on('error', err => {
      // 4 = bad user name or password, 5 = not authorised: retrying won't help.
      if (err && (err.code === 4 || err.code === 5)) {
        client.end(true);
        client = null;
        askLogin('The broker refused that user name or password.');
      } else {
        brokerProblem = "Can't reach the broker - retrying";
      }
      showStatus();
    });
    client.on('close', () => {
      connected = false;
      if (!everConnected && client) brokerProblem = "Can't reach the broker - check the address";
      showStatus();
    });
    showStatus();
  }

  // fetch() calls wait (a little) for the broker connection, rather than fail at once.
  function ready(ms) {
    if (connected) return Promise.resolve();
    return new Promise((resolve, reject) => {
      const go = () => { clearTimeout(timer); resolve(); };
      const timer = setTimeout(() => {
        readyWaiters = readyWaiters.filter(w => w !== go);
        reject(new Error('not connected to the broker'));
      }, ms);
      readyWaiters.push(go);
    });
  }

  // ===================== messages from the box =====================
  function onMessage(topic, payload) {
    if (topic === TOPIC.status) { boxOnline = utf8.decode(payload) === 'online'; showStatus(); return; }
    if (topic === TOPIC.now) {
      const text = clean(utf8.decode(payload));
      latest = {text, json: JSON.parse(text), at: Date.now()};
      showStatus();
      return;
    }
    if (topic === TOPIC.reply) {
      // "<id> <code> [more]\n<body>": the first line says which request it answers.
      const nl = payload.indexOf(10);
      if (nl < 0) return;
      const head = utf8.decode(payload.subarray(0, nl)).split(' ');
      const handler = waiting.get(head[0]);
      if (handler) lastHeard = Date.now();
      if (handler) handler(+head[1], head, payload.subarray(nl + 1));   // not ours? Someone else's page: ignore
    }
  }

  // ===================== asking the box =====================
  function send(firstLine, body) { client.publish(TOPIC.req, firstLine + '\n' + body); }

  function ask(target, body, pin) {
    return new Promise((resolve, reject) => {
      const id = newId();
      const timer = setTimeout(() => { waiting.delete(id); reject(new Error('no answer from the box')); }, TIMEOUT_MS);
      waiting.set(id, (code, head, data) => {
        clearTimeout(timer);
        waiting.delete(id);
        resolve({code, text: utf8.decode(data)});
      });
      send(`${id} ${target}${pin ? ' ' + pin : ''}`, body);
    });
  }

  // ----- Under the hood: the PIN -----
  // waitS: seconds before Unlock works again (the box makes every PIN wait 5 s
  // after a wrong one). never: no PIN on the box at all.
  let pinTimer = 0;
  function askPin(problem, waitS, never) {
    $('rmPinErr').textContent = problem || '';
    $('rmPin').hidden = false;
    const go = $('rmPinGo');
    clearInterval(pinTimer);
    let left = waitS || 0;
    const tick = () => {
      go.disabled = never || left > 0;
      go.textContent = left > 0 ? `Wait ${left} s` : 'Unlock';
      if (left-- <= 0) clearInterval(pinTimer);
    };
    tick();
    if (left >= 0) pinTimer = setInterval(tick, 1000);
  }
  $('rmPinForm').onsubmit = e => {
    e.preventDefault();
    const pin = e.target.elements.pin.value.trim();
    if (!/^\S{1,32}$/.test(pin)) { $('rmPinErr').textContent = 'No spaces, please.'; return; }
    store.set('sessionStorage', 'droog.pin', pin);
    location.reload();   // start the page again, now with the PIN
  };

  // A new PIN is tried by ONE request first; any others wait for the box's
  // verdict. Otherwise the page's first two requests (live details and
  // settings) would both be refused: the second one inside the 5 s wait.
  let pinState = 'untried';        // untried -> trying -> good
  let pinWaiters = [];

  async function hoodAsk(target, body) {
    const pin = store.get('sessionStorage', 'droog.pin');
    if (!pin) {
      if ($('rmPin').hidden) askPin('');   // already showing? Keep its message
      throw new Error('enter the PIN first');
    }
    if (pinState === 'trying') {
      const go = await new Promise(resolve => pinWaiters.push(resolve));
      if (!go) throw new Error('the PIN was not accepted');
    }
    const first = pinState === 'untried';
    if (first) pinState = 'trying';
    const verdict = ok => { if (first) { pinState = ok ? 'good' : 'untried'; pinWaiters.splice(0).forEach(w => w(ok)); } };

    let r;
    try { r = await ask(target, body, pin); }
    catch (e) { verdict(false); throw e; }
    if (r.code === 401) { store.del('sessionStorage', 'droog.pin'); askPin('Wrong PIN.', 5); }
    // 429 = "wait 5 s": someone just got it wrong. A PIN still being tried is
    // tried again after the wait; one that already worked just waits it out.
    if (r.code === 429 && first) { store.del('sessionStorage', 'droog.pin'); askPin('A wrong PIN was just tried: wait 5 s, then again.', 5); }
    if (r.code === 403) askPin('No PIN is set on the box: add HOOD_PIN to secrets.h and flash it over USB.', 0, true);
    verdict(r.code !== 401 && r.code !== 429 && r.code !== 403);
    return r;
  }

  // ----- /api/now: the copy the box keeps at the broker -----
  async function nowAnswer() {
    // "I'm watching": the box then sends readings every 2 s, for a minute.
    if (Date.now() - lastWatch > 20000) { lastWatch = Date.now(); send(`${newId()} /watch`, ''); }
    for (let waited = 0; !latest && waited < 10000; waited += 100) await sleep(100);
    if (!latest) throw new Error('no readings from the box yet');
    // Box offline: hand over its last readings ONCE, so the page shows them;
    // after that say "no answer", so the page's own dot turns red too.
    if (boxOnline === false) {
      if (servedOffline) throw new Error('the box is offline');
      servedOffline = true;
    } else {
      servedOffline = false;
    }
    return jsonResponse(200, latest.text);
  }

  // ----- /log: only what's new since last time -----
  function logOnce(name, from) {
    return new Promise((resolve, reject) => {
      const id = newId(), parts = [];
      let at = from, timer;
      const finish = (err, value) => { clearTimeout(timer); waiting.delete(id); err ? reject(err) : resolve(value); };
      const arm = () => { clearTimeout(timer); timer = setTimeout(() => finish(new Error('the log stopped coming')), TIMEOUT_MS); };
      waiting.set(id, (code, head, data) => {
        if (code !== 200) return finish(new Error('the box said ' + code));
        const pieceFrom = +head[2], total = +head[3];   // "<id> 200 <from> <total>"
        if (pieceFrom !== at) return finish(new Error('a piece of the log went missing'));
        parts.push(data.slice());                       // a copy: the library may reuse its buffer
        at += data.length;
        arm();
        if (at >= total) finish(null, {total, data: join(parts)});
      });
      arm();
      send(`${id} /log?file=${encodeURIComponent(name)}&from=${from}`, '');
    });
  }
  async function fetchLog(name, from) {
    for (let attempt = 1; ; attempt++) {
      try { return await logOnce(name, from); }
      catch (e) { if (attempt >= 4) throw e; await sleep(1500); }   // busy, or a piece lost: try again
    }
  }
  async function logAnswer(name) {
    let have = logs[name] || new Uint8Array(0);
    let got = await fetchLog(name, have.length);
    if (got.total < have.length) {               // shorter than what we have: it's a new file
      have = new Uint8Array(0);
      got = await fetchLog(name, 0);
    }
    logs[name] = join([have, got.data]);
    return new Response(strip(utf8.decode(logs[name])), {status: 200, headers: {'Content-Type': 'text/csv'}});
  }

  // ===================== the page's fetch(), answered over the broker =====================
  window.fetch = async (input, init) => {
    const url = typeof input === 'string' ? input : input.url;
    if (!url.startsWith('/')) return realFetch(input, init);   // GitHub, fonts: the real internet
    const [path, query = ''] = url.split('?');
    const body = init && init.body ? String(init.body) : '';  // a form: "key=fan_step&value=4"
    await ready(15000);
    if (path === '/api/now') return nowAnswer();
    if (boxOnline === false) throw new Error('the box is offline');
    if (path === '/log') return logAnswer(new URLSearchParams(query).get('file'));
    const target = query ? `${path}?${query}` : path;
    const r = HOOD.includes(path) ? await hoodAsk(target, body) : await ask(target, body, '');
    return jsonResponse(r.code, clean(r.text));
  };

  // The log links ("/log?file=...&download=1") would lead nowhere here: fetch
  // the file over the broker instead, and hand it to the browser to save.
  document.addEventListener('click', async e => {
    const a = e.target.closest && e.target.closest('a[href^="/log?"]');
    if (!a) return;
    e.preventDefault();
    const name = new URLSearchParams(a.getAttribute('href').split('?')[1]).get('file');
    const was = a.textContent;
    a.textContent = name + ' (downloading…)';
    try {
      const blob = await (await window.fetch('/log?file=' + name)).blob();
      const link = document.createElement('a');
      link.href = URL.createObjectURL(blob);
      link.download = name;
      link.click();
      setTimeout(() => URL.revokeObjectURL(link.href), 10000);
    } catch (err) { alert("Couldn't download " + name + ': ' + err.message); }
    a.textContent = was;
  }, true);

  // ===================== start =====================
  const login = store.get('localStorage', 'droog.login') || store.get('sessionStorage', 'droog.login');
  if (login) connect(login);
  else askLogin('');
  showStatus();
})();
