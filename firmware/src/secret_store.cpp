// secret_store.cpp - see secret_store.h for the behaviour.

#include "secret_store.h"
#include <Preferences.h>

// A release build must never see secrets.h, even when it's sitting right there
// on the laptop that builds it: that's what keeps the secrets out of the .bin.
#if __has_include("secrets.h") && !defined(DROOG_RELEASE)
#include "secrets.h"
#endif

// A line that isn't in secrets.h counts as "not in this build" ("").
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#ifndef NTFY_TOPIC
#define NTFY_TOPIC ""
#endif
#ifndef MQTT_HOST
#define MQTT_HOST ""
#endif
#ifndef MQTT_USER
#define MQTT_USER ""
#endif
#ifndef MQTT_PASS
#define MQTT_PASS ""
#endif
#ifndef HOOD_PIN
#define HOOD_PIN ""
#endif

namespace {
// One secret: its key in flash, the value compiled into THIS build (maybe ""),
// and the value in use. Secrets that belong together are one GROUP: the Wi-Fi
// name and password are saved together, so an open network's empty password
// still replaces an old one.
struct Item {
  const char* key;      // NVS keys: 15 characters at most
  uint8_t     group;
  const char* built;
  char        value[72];
};

Item items[] = {
  {"wifiName",  0, WIFI_SSID,     ""},
  {"wifiPass",  0, WIFI_PASSWORD, ""},
  {"ntfyTopic", 1, NTFY_TOPIC,    ""},
  {"mqttHost",  2, MQTT_HOST,     ""},
  {"mqttUser",  2, MQTT_USER,     ""},
  {"mqttPass",  2, MQTT_PASS,     ""},
  {"hoodPin",   3, HOOD_PIN,      ""},
};
constexpr size_t COUNT = sizeof(items) / sizeof(items[0]);
constexpr const char* GROUP_NAME[] = {"Wi-Fi", "phone topic", "cloud login", "hood PIN"};
enum Index { WIFI_NAME, WIFI_PASS, NTFY, MQTT_HOST_I, MQTT_USER_I, MQTT_PASS_I, PIN };

// Is this group in this build? Its FIRST item decides (the Wi-Fi name, the host...).
bool groupBuilt(uint8_t g) {
  for (const Item& it : items) if (it.group == g) return it.built[0] != '\0';
  return false;
}
}  // namespace

namespace Secrets {

void begin() {
  Preferences nvs;
  nvs.begin("droogkeys", /*readOnly=*/false);

  const char* saved[4] = {};   // which groups were saved, for one tidy log line
  uint8_t savedCount = 0;
  for (uint8_t g = 0; g < 4; g++) {
    if (!groupBuilt(g)) continue;
    bool changed = false;
    for (Item& it : items) {
      if (it.group != g) continue;
      char old[sizeof(it.value)] = "";
      nvs.getString(it.key, old, sizeof(old));            // what's in flash now ("" if nothing)
      if (strcmp(old, it.built) != 0) {                    // only write what changed
        nvs.putString(it.key, it.built);
        changed = true;
      }
    }
    if (changed) saved[savedCount++] = GROUP_NAME[g];
  }

  for (Item& it : items) nvs.getString(it.key, it.value, sizeof(it.value));   // load them all
  nvs.end();

  // Never the values themselves - Serial logs get copied and pasted.
  Serial.print("Secrets: ");
  for (uint8_t g = 0; g < 4; g++) {
    bool set = false;
    for (const Item& it : items) if (it.group == g && it.value[0] != '\0') set = true;
    Serial.printf("%s%s %s", g ? ", " : "", GROUP_NAME[g], set ? "set" : "NOT set");
  }
  if (savedCount) {
    Serial.print(" - saved to flash from this build:");
    for (uint8_t i = 0; i < savedCount; i++) Serial.printf(" %s", saved[i]);
  }
  Serial.println();
}

const char* wifiName()     { return items[WIFI_NAME].value; }
const char* wifiPassword() { return items[WIFI_PASS].value; }
const char* ntfyTopic()    { return items[NTFY].value; }
const char* mqttHost()     { return items[MQTT_HOST_I].value; }
const char* mqttUser()     { return items[MQTT_USER_I].value; }
const char* mqttPassword() { return items[MQTT_PASS_I].value; }
const char* hoodPin()      { return items[PIN].value; }

}  // namespace Secrets
