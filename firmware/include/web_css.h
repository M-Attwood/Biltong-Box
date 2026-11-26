// web_css.h - the Droog look, shared by the dashboard (web_page.h) and the
// Under the hood page (web_hood.h). Served once at /droog.css; the browser keeps
// it, so switching pages doesn't fetch it again. From marketing/droog.html.

#pragma once

constexpr const char DROOG_CSS[] = R"CSS(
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
.alert.note{border-left-color:var(--cool)}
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

/* ---- the Under the hood page (v1.1.0) ---- */
footer a{color:var(--meat)}
.grid2{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:18px;margin-top:26px}
.card{background:var(--surface);border-radius:16px;padding:18px 18px 12px}
.card h3{font-size:22px;margin-bottom:10px}
.kv{width:100%;border-collapse:collapse;font-size:14px}
.kv th{text-align:left;font-weight:400;color:var(--muted);padding:7px 12px 7px 0;vertical-align:top;width:46%;border-top:1px solid var(--line)}
.kv td{font-family:var(--mono);font-variant-numeric:tabular-nums;font-size:13px;padding:7px 0;border-top:1px solid var(--line);overflow-wrap:anywhere}
.kv tr:first-child th,.kv tr:first-child td{border-top:0}
.kv small{color:var(--muted);font-size:11px}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.btn{font-family:var(--mono);font-size:13px;letter-spacing:.06em;text-transform:uppercase;border:1px solid var(--line);
  background:var(--bg);color:var(--ink);padding:9px 16px;border-radius:999px;cursor:pointer}
.btn:hover{border-color:var(--meat)}
.btn.on{background:var(--meat);border-color:var(--meat);color:#fff}
.btn.warn{border-color:var(--fault);color:var(--fault)}
.btn:disabled{opacity:.45;cursor:default}
.slider-val{font-family:var(--display);font-weight:800;font-size:40px;line-height:1;margin-bottom:8px}
input[type=range]{width:100%;accent-color:var(--meat)}
.msg{font-family:var(--mono);font-size:12px;color:var(--muted);margin-top:10px;min-height:1.3em}
.msg.good{color:var(--ok)}.msg.bad{color:var(--fault)}
.pill{display:inline-block;font-family:var(--mono);font-size:11px;letter-spacing:.06em;text-transform:uppercase;
  padding:1px 8px;border-radius:999px;border:1px solid var(--line)}
.pill.ok{color:var(--ok);border-color:var(--ok)}.pill.bad{color:var(--fault);border-color:var(--fault)}
.pill.warn{color:var(--heat);border-color:var(--heat)}
.meter{height:5px;border-radius:3px;background:var(--line);overflow:hidden;margin-top:5px}
.meter span{display:block;height:100%;background:var(--heat)}
.set-row{display:grid;grid-template-columns:minmax(0,1fr) 88px 52px auto;gap:6px 10px;align-items:center;padding:9px 0;border-top:1px solid var(--line)}
.card h3+.set-row{border-top:0}
.set-row label{font-size:14px;line-height:1.3}
.set-row label small{display:block;color:var(--muted);font-family:var(--mono);font-size:11px;margin-top:2px}
.set-row input{width:100%;font-family:var(--mono);font-size:14px;padding:6px 8px;border:1px solid var(--line);
  border-radius:8px;background:var(--bg);color:var(--ink);text-align:right}
.set-row input.changed{border-color:var(--heat)}.set-row input.bad{border-color:var(--fault)}
.set-row .unit{font-family:var(--mono);font-size:12px;color:var(--muted)}
.set-row .btn{padding:6px 12px;font-size:12px}
.set-err{grid-column:1/-1;color:var(--fault);font-family:var(--mono);font-size:12px}
.set-err:empty{display:none}
@media (max-width:480px){.set-row{grid-template-columns:minmax(0,1fr) 52px auto}.set-row label{grid-column:1/-1}
  .set-row span:first-of-type{grid-column:1}}
)CSS";
