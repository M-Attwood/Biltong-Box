// broker_and_box.js - try the remote dashboard (docs/remote/) on this PC,
// without the real box and without HiveMQ Cloud. It runs two things:
//
//   1. A local MQTT broker (aedes): MQTT on port 1883, and WebSockets on port
//      9884 at /mqtt - like HiveMQ Cloud's 8884, which Windows often reserves -
//      without TLS: it's all on this PC.
//      User name "test", password "test" - anything else is refused, so the
//      wrong-login path can be tried too.
//   2. A pretend box. It speaks exactly the box's cloud language
//      (firmware/include/cloud_link.h) and gets its answers from the dashboard
//      mock (firmware/tools/dashboard_mock.py), which must be running on port 8766.
//      Its Under the hood PIN is 1234.
//
// To try it:
//   python firmware/tools/dashboard_mock.py 8766
//   cd firmware/tools/remote_test   then   npm install   then   npm start
//   python -m http.server 8767 --directory docs/remote   (in the project folder)
//   open http://localhost:8767 and log in with: ws://localhost:9884/mqtt, test, test
//
// Type "off" + Enter here to unplug the pretend box (the broker then sends its
// last will, "offline"), and "on" + Enter to plug it back in. Or publish "off" /
// "on" to the topic droog-test/box (for scripted tests).

'use strict';
const net = require('net');
const http = require('http');
const { Aedes } = require('aedes');
const { WebSocketServer, createWebSocketStream } = require('ws');
const mqtt = require('mqtt');

const MOCK = 'http://127.0.0.1:8766';
const BOX = 'box1';
const T = { status: `droog/${BOX}/status`, now: `droog/${BOX}/now`, req: `droog/${BOX}/req`, reply: `droog/${BOX}/reply` };
const PIN = '1234';
const HOOD = ['/api/tech', '/api/settings', '/api/control', '/api/set', '/api/settings/reset', '/api/ota'];
const LOG_CHUNK = 3 * 1024;
const WS_PORT = 9884;

// ---------- 1. the broker ----------
async function startBroker() {
  const broker = await Aedes.createBroker();
  broker.authenticate = (client, user, pass, done) => {
    const ok = user === 'test' && pass && pass.toString() === 'test';
    if (!ok) {
      const err = new Error('bad user name or password');
      err.returnCode = 4;
      return done(err, false);
    }
    done(null, true);
  };
  broker.on('publish', packet => {   // the scripted switch: droog-test/box = off | on
    if (packet.topic !== 'droog-test/box') return;
    const cmd = packet.payload.toString();
    setTimeout(() => { if (cmd === 'off') unplug(); if (cmd === 'on' && !box) plugIn(); }, 0);
  });
  net.createServer(broker.handle).listen(1883, '127.0.0.1');
  const web = http.createServer();
  new WebSocketServer({ server: web, path: '/mqtt' })
    .on('connection', socket => broker.handle(createWebSocketStream(socket)));
  web.listen(WS_PORT, '127.0.0.1');
  console.log(`Broker: mqtt://localhost:1883 and ws://localhost:${WS_PORT}/mqtt (user test, password test)`);
}

// ---------- 2. the pretend box ----------
let box = null, watchUntil = 0, wrongAt = 0, nowTimer = null;

function ask(method, path, body) {
  return new Promise((resolve, reject) => {
    const req = http.request(MOCK + path, { method, headers: body !== undefined ? { 'Content-Type': 'application/x-www-form-urlencoded', 'Content-Length': Buffer.byteLength(body) } : {} }, res => {
      const parts = [];
      res.on('data', d => parts.push(d));
      res.on('end', () => resolve({ code: res.statusCode, data: Buffer.concat(parts) }));
    });
    req.on('error', reject);
    if (body !== undefined) req.write(body);
    req.end();
  });
}

function reply(id, code, json) {
  box.publish(T.reply, Buffer.concat([Buffer.from(`${id} ${code}\n`), Buffer.from(json)]));
}

async function sendNow() {
  try {
    const r = await ask('GET', '/api/now');
    box.publish(T.now, r.data, { retain: true });
  } catch (e) { console.log('Box: the dashboard mock is not running on port 8766'); }
}

function scheduleNow() {
  clearTimeout(nowTimer);
  const watched = Date.now() < watchUntil;
  nowTimer = setTimeout(async () => { if (box && box.connected) await sendNow(); scheduleNow(); }, watched ? 2000 : 60000);
}

async function handle(text) {
  const nl = text.indexOf('\n');
  const [id, target, pin] = (nl < 0 ? text : text.slice(0, nl)).split(' ');
  const body = nl < 0 ? '' : text.slice(nl + 1);
  const [path, query = ''] = target.split('?');
  console.log(`Box: ${id} ${path}${query ? '?' + query : ''}${pin ? ' (with PIN)' : ''}`);

  if (path === '/watch') {
    const was = Date.now() < watchUntil;
    watchUntil = Date.now() + 60000;
    if (!was) { await sendNow(); scheduleNow(); }
    return;
  }
  if (path === '/api/now' || path === '/api/files') {
    const r = await ask('GET', path);
    return reply(id, r.code, r.data);
  }
  if (path === '/log') {
    const q = new URLSearchParams(query);
    const from = parseInt(q.get('from') || '0', 10);
    const r = await ask('GET', `/log?file=${encodeURIComponent(q.get('file'))}&from=${from}`);
    const total = from + r.data.length;
    let at = from;
    do {   // at least one piece, even an empty one
      const piece = r.data.subarray(at - from, at - from + LOG_CHUNK);
      box.publish(T.reply, Buffer.concat([Buffer.from(`${id} 200 ${at} ${total}\n`), piece]));
      at += piece.length;
    } while (at < total);
    return;
  }
  if (!HOOD.includes(path)) return reply(id, 404, '{"ok":false,"error":"no such path"}');

  // Under the hood: the PIN, like cloud_link.cpp - any number of tries, but
  // after a wrong one every PIN waits 5 s.
  if (Date.now() - wrongAt < 5000) return reply(id, 429, '{"ok":false,"error":"wait 5 s after a wrong PIN"}');
  if (pin !== PIN) {
    wrongAt = Date.now();
    return reply(id, 401, '{"ok":false,"error":"wrong PIN"}');
  }
  const post = !['/api/tech', '/api/settings'].includes(path);
  const r = await ask(post ? 'POST' : 'GET', path, post ? body : undefined);
  reply(id, r.code, r.data);
}

function plugIn() {
  box = mqtt.connect('mqtt://127.0.0.1:1883', {
    clientId: `droog-${BOX}`, username: 'test', password: 'test', keepalive: 30,
    will: { topic: T.status, payload: Buffer.from('offline'), qos: 1, retain: true },
  });
  box.on('connect', async () => {
    console.log('Box: connected (online)');
    box.subscribe(T.req);
    box.publish(T.status, 'online', { retain: true });
    await sendNow();
    scheduleNow();
  });
  box.on('message', (topic, payload) => handle(payload.toString()).catch(e => console.log('Box:', e.message)));
}

function unplug() {
  // Not a polite goodbye: just cut the line, like a power cut. The broker
  // notices and sends the box's last will ("offline").
  if (!box) return;
  box.stream.destroy();
  box.end(true);
  box = null;
  clearTimeout(nowTimer);
  console.log('Box: unplugged - the broker sends "offline"');
}

(async () => {
  await startBroker();
  plugIn();
  process.stdin.on('data', d => {
    const cmd = d.toString().trim();
    if (cmd === 'off') unplug();
    if (cmd === 'on' && !box) plugIn();
  });
})();
