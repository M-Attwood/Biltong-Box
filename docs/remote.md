# Remote: the box from anywhere

From v1.2.0 the dashboard and Under the hood work from anywhere, not just on the home Wi-Fi. New firmware can be installed over the internet too.

```mermaid
flowchart LR
  BOX["Droog box<br/>(home Wi-Fi)"] -- "MQTT over TLS · port 8883<br/>connects OUT" --> BROKER(("HiveMQ Cloud<br/>MQTT broker"))
  PHONE["phone or laptop<br/>anywhere"] -- "secure WebSocket · port 8884" --> BROKER
  PAGES["GitHub Pages<br/>docs/remote/"] -- "the pages" --> PHONE
  BOX -- "HTTPS: firmware.bin" --> GH["GitHub releases"]
```

## Why a broker

A phone on mobile data can't reach a box behind a home router: the router lets nothing in from outside. So both connect **out** to a meeting point on the internet, an **MQTT broker** (HiveMQ Cloud, free), and it passes messages between them. Nothing on the router needs changing, and the box is never open to the internet.

**MQTT in four words.**
- **Publish** a message to a **topic**, a name like `droog/box1/now`.
- Anyone who **subscribed** to that topic gets a copy, from the **broker**.
- A **retained** message is kept by the broker, so a page opened at 3 am sees the last readings at once.
- The **last will** is a message the box leaves with the broker when it connects: "if I vanish, tell everyone `offline`". So the page knows even after a power cut.

## The pages are the box's own

The remote pages in [`docs/remote/`](remote/) are made by `firmware/tools/build_remote.py` from the same `web_page.h`, `web_hood.h` and `web_css.h` the box serves at home, so they can never drift apart.

[`remote.js`](remote/remote.js) loads first and takes over the page's `fetch()`:

| The page asks for | remote.js answers with |
|---|---|
| `/api/now` | the latest readings the box published (retained at the broker) |
| anything else | a request on `droog/box1/req`, matched to its answer on `droog/box1/reply` |
| Under the hood | the same, plus the PIN |

## The topics

| Topic | Direction | What |
|---|---|---|
| `droog/box1/status` | box → pages | `online`, or `offline` (the last will). Retained |
| `droog/box1/now` | box → pages | `/api/now`'s JSON. Retained. Every 60 s, or every 2 s while a page is open |
| `droog/box1/req` | page → box | `<id> <path> [<PIN>]`, a line break, then the form, e.g. `k3x9 /api/set 1234` + `key=fan_step&value=4` |
| `droog/box1/reply` | box → pages | `<id> <code>`, a line break, then the JSON. A log piece: `<id> 200 <from> <total>`, then the CSV bytes |

- **Logs travel in 3 KB pieces.** The page asks only for what's new (`/log?file=…&from=<bytes it has>`), so the charts' 2-minute refresh costs a few hundred bytes, not the whole file.
- **Every change goes through the same checks as at home.** `WebDashboard::control()`, `set()`, `resetSettings()` and `update()` are shared by the web server and the cloud link.

## Security, in layers

1. **TLS.** Both connections are encrypted, and the box checks the broker's certificate against [`trusted_roots.h`](../firmware/include/trusted_roots.h).
2. **The broker login.** Without it, nothing at all. The box and the browser each have their own.
3. **The PIN.**
   - The login lets you **watch**. Only the PIN lets you **change** things: everything on Under the hood.
   - The box checks the PIN, not the page.
   - Wrong PINs: as many tries as you like, but after each wrong one the box makes **every** PIN wait 5 seconds. For a 4-digit PIN that's up to ~14 hours of guessing.
   - No PIN set on the box: the remote hood stays locked.
4. **The box's own checks.** Every value is range-checked as at home. The safety layers (35 °C ceiling, interlocks, heater time limits, watchdog) can't be switched off from anywhere.
5. **No secrets in public firmware.**
   - Release firmware is built without `secrets.h`. It reads the logins from the box's flash, where a USB build put them ([`secret_store.h`](../firmware/include/secret_store.h)).
   - `remote.js` strips the characters `<`, `>`, `"` and backticks from everything the box sends before the page sees it, so a message published by someone else can't inject HTML.

## Firmware updates over the internet

1. Push a version tag (`v1.2.1`). The [GitHub Action](../.github/workflows/release.yml) builds the **release** firmware and attaches `firmware.bin` to a GitHub release.
2. Under the hood → **Firmware** → *Check GitHub* → *Install v1.2.1*.
3. The box downloads it from `github.com/M-Attwood/Biltong-Box/releases/download/<tag>/firmware.bin`.
   - It builds that address itself, from the tag, so nothing else can be installed.
   - The download goes into the **spare** firmware slot (the flash holds two, `app0` and `app1`), so the running firmware is never touched.
   - The heater is held off meanwhile.
4. `Update.end()` checks the whole image: its SHA-256 must match. Only then does the box switch slots and restart. The batch carries on where it was.
5. **Rollback.** The new firmware runs **on trial**. It must run for 2 minutes and reach the cloud. If it crashes, freezes (the watchdog restarts it) or can't get online within 10 minutes, the bootloader goes back to the old slot by itself. A phone message says how it went.

## Setting it up

Do steps 1–3 **before the box is out of reach**: the logins only get into the box over USB.

1. **HiveMQ Cloud** (free, [console.hivemq.cloud](https://console.hivemq.cloud)): create a *Serverless* cluster.
   - Note its address, like `abc123.s1.eu.hivemq.cloud`.
   - Under *Access Management*, make **two** credentials, both *Publish and Subscribe*: one for the box, one for your browser.
2. **`firmware/include/secrets.h`**: add the box's login and the PIN:
   ```cpp
   #define MQTT_HOST "abc123.s1.eu.hivemq.cloud"
   #define MQTT_USER "the box's user name"
   #define MQTT_PASS "the box's password"
   #define HOOD_PIN  "your PIN"
   ```
3. **Flash over USB** (`pio run -t upload`). The Serial Monitor shows:
   - `Secrets: … saved to flash from this build`
   - then `Cloud: connected`
   - `n` shows the cloud link's state at any time.
4. **GitHub:**
   - Make the repository **public**: GitHub Pages and release downloads need it on a free account.
   - Then *Settings → Pages → Deploy from a branch → `main`, `/docs`*.
5. **Open** `https://m-attwood.github.io/Biltong-Box/remote/` on your phone.
   - Log in with the **browser** credential and tick *Remember*.
   - Add it to your home screen.

## Trying it without the box

A local broker and a pretend box live in `firmware/tools/remote_test/`:

```bash
python firmware/tools/dashboard_mock.py 8766
cd firmware/tools/remote_test && npm install && npm start
python -m http.server 8767 --directory docs/remote
```

Open `http://localhost:8767`. The test login is:
- broker `ws://localhost:9884/mqtt`
- user `test`, password `test`
- the pretend box's PIN: `1234`

Type `off` in the broker's window to unplug the pretend box and see the offline view.
