// Copy this file to "secrets.h" (same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must never be committed.

#pragma once

#define STASSID "your-wifi-network-name"
#define STAPSK  "your-wifi-password"

// Approximate position of the sign, in decimal degrees (north and east are
// positive, south and west negative). Used only to work out sunset for the
// dusk-to-night schedule; to about 0.1 degree (roughly 10 km) is plenty. These
// are EXAMPLE values (central London): replace them with your own.
#define SITE_LATITUDE   51.5
#define SITE_LONGITUDE  -0.1

// Optional: protect over-the-air updates with a password. If left undefined,
// anyone on your WiFi can flash the sign. When set, enter the same password
// when the IDE or espota asks for it (espota: add  -a <password>).
// #define OTAPSK "choose-a-password"
