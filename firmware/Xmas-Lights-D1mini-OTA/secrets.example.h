// Copy this file to "secrets.h" (same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must never be committed.

#pragma once

#define STASSID "your-wifi-network-name"
#define STAPSK  "your-wifi-password"

// Optional: protect over-the-air updates with a password. If left undefined,
// anyone on your WiFi can flash the sign. When set, enter the same password
// when the IDE or espota asks for it (espota: add  -a <password>).
// #define OTAPSK "choose-a-password"
