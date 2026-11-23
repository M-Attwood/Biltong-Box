# Licensing

Copyright © 2026 Michael Attwood. All rights reserved, except as set out below.

Droog (the firmware, tools, web pages, designs and documentation in this repository) is **dual-licensed**. You can use it under **either** of these licences.

## 1. Open source: GNU GPL v3

Free to use under the [GNU General Public License, version 3](LICENSE) (`GPL-3.0-only`).

**You may** use, study, change and share it, for any purpose. That includes building your own box.

**In return, if you share it or a device running it**, you must:
- keep the copyright notices and credit the original author;
- give the people you share it with the **full source code**, including your changes, under the same GPL v3 licence;
- let them install their own modified versions on the device (GPL v3's "installation information" rule).

**What this rules out:** turning Droog, or something built on it, into a closed-source product.

## 2. Commercial licence

**Want to use Droog in a closed-source or commercial product?** For example:
- selling devices that run it, or a modified version of it, without releasing your source code;
- building it into a product you don't want to open up.

**Contact me for a commercial licence:** reach me through my GitHub profile, [@M-Attwood](https://github.com/M-Attwood). Fees or royalties are agreed case by case.

## Contributions

Contributions are welcome. To keep this dual licence possible, I can only accept a pull request once you agree that your contribution may be released under both licences above.

## Third-party parts

These keep their own licences:
- the Arduino-ESP32 core and ESP-IDF;
- the U8g2 display library;
- the Google Fonts the web pages load (SIL Open Font License);
- the root certificates in `firmware/include/trusted_roots.h` (ISRG, USERTrust, DigiCert), which are public data;
- MQTT.js (MIT licence), which the remote pages load from a CDN;
- the test kit's npm packages in `firmware/tools/remote_test/` (aedes, mqtt, ws: MIT licence), which are never part of the firmware.
