// secrets.example.h - a TEMPLATE. Don't put your real password in this file.
//
// 1. Copy this file to secrets.h, in this same folder (include/).
// 2. Type your Wi-Fi name and password into the COPY.
//
// secrets.h is listed in .gitignore, so git never records it: the password
// stays on this PC and on the board. No secrets.h? The firmware still builds;
// Wi-Fi just stays off.
//
// The ESP32 only speaks 2.4 GHz Wi-Fi. A router that combines 2.4 and 5 GHz
// under one name is fine.

#pragma once

#define WIFI_SSID     "your-wifi-name"
#define WIFI_PASSWORD "your-wifi-password"

// Phone messages (step 14): the ntfy topic you subscribe to in the ntfy app.
// Anyone who knows it can read the messages, so make it long and random,
// e.g. "biltong-" plus 16 random letters and numbers. Letters, numbers, - and _
// only. Leave this line out and phone messages stay off.
#define NTFY_TOPIC    "biltong-change-this-to-something-random"
