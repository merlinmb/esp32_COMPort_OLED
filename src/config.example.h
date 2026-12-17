#pragma once

// =============================================================================
//  ESP32 Live COM Port Monitor — Configuration
//  Copy to config.h and edit the values to match your network.
// =============================================================================

// --- Device ---------------------------------------------------------------
// Used for the MQTT stat/<name>/... topics and the mDNS host name
#define DEVICE_NAME "com-monitor"

// --- Wi-Fi ----------------------------------------------------------------
#define WIFI_SSID "examplessid"
#define WIFI_PASSWORD "examplepassword"
#define WIFI_CONNECT_TIMEOUT_MS 20000UL // Give up after 20 s, retry later
#define WIFI_AP_SSID "COM-Monitor"
#define WIFI_AP_PASSWORD "commonitor"

// --- MQTT -----------------------------------------------------------------
#define MQTT_ENABLED 1
#define MQTT_BROKER "192.168.1.55"
#define MQTT_PORT 1883
#define MQTT_CLIENT_ID "esp32-com-monitor"

// --- Web server -----------------------------------------------------------
#define WEB_SERVER_PORT 80

// --- Port list ------------------------------------------------------------
#define PORTS_MAX 16                     // Entries kept from the PC payload
#define PORTS_NEW_HIGHLIGHT_MS 15000UL   // How long a new port is inverted
#define PORTS_STALE_MS 120000UL          // No update for this long = PC offline

// --- OLED Display ---------------------------------------------------------
#define DISPLAY_SDA 21
#define DISPLAY_SCL 22
#define DISPLAY_PAGE_MS 4000UL // Page flip interval when > 3 ports
