// =============================================================================
//  ESP32 Live COM Port Monitor
//  Lolin / D1 Mini ESP32 + SH1106 128x64 I2C OLED
//
//  Architecture:
//    - Wi-Fi STA mode (setup AP fallback if the network is unavailable)
//    - WebServer — receives POST /ports (JSON) from windows/com_watcher.py
//    - mDNS — reachable as http://<DEVICE_NAME>.local/
//    - U8g2 — shows connected COM ports, newest first, new ones inverted
//    - PubSubClient — retained online/offline status and init stat
//
// =============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>

#include "config.h"
#include "mqtt_handler.h"
#include "web_server.h"
#include "display.h"

// ============================================================================
//  Wi-Fi connection
// ============================================================================
static void wifi_connect() {
    Serial.printf("[WiFi] Connecting to '%s'", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println("\n[WiFi] Timed out - starting setup access point");
            WiFi.mode(WIFI_AP_STA);
            WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD);
            Serial.printf("[WiFi] AP '%s' — IP: %s\n", WIFI_AP_SSID,
                WiFi.softAPIP().toString().c_str());
            display_boot_status("Wi-Fi AP ready");
            return;
        }
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\n[WiFi] Connected — IP: %s\n",
        WiFi.localIP().toString().c_str());
}

// Non-blocking: kicks off a reconnect and returns. If still offline on the
// next check (~30 s later), the setup AP is started.
static void wifi_ensure_connected() {
    static bool s_wasOffline = false;
    if (WiFi.status() == WL_CONNECTED) {
        if (s_wasOffline) {
            Serial.printf("[WiFi] Reconnected — IP: %s\n",
                WiFi.localIP().toString().c_str());
        }
        s_wasOffline = false;
        return;
    }
    Serial.println("[WiFi] Offline - reconnecting in background");
    WiFi.reconnect();
    if (s_wasOffline) {
        if (WiFi.getMode() != WIFI_AP_STA) {
            WiFi.mode(WIFI_AP_STA);
            WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD);
            Serial.printf("[WiFi] AP '%s' — IP: %s\n", WIFI_AP_SSID,
                WiFi.softAPIP().toString().c_str());
        }
    }
    s_wasOffline = true;
}

// ============================================================================
//  setup()
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n\n=== COM Port Monitor booting ===");

    display_init();

    // 1. Wi-Fi (blocking until connected or timeout)
    display_boot_status("Connecting Wi-Fi...");
    wifi_connect();

    // 2. mDNS: http://<DEVICE_NAME>.local/ports
    if (MDNS.begin(DEVICE_NAME)) {
        MDNS.addService("http", "tcp", WEB_SERVER_PORT);
        Serial.printf("[mDNS] http://%s.local/\n", DEVICE_NAME);
    }

    // 3. MQTT client
    display_boot_status("Starting MQTT...");
    mqtt_init();

    // 4. Web server
    display_boot_status("Starting web server...");
    web_server_init();

    display_boot_status("Setup complete");
    Serial.println("[BOOT] Setup complete\n");
}

// ============================================================================
//  loop()
// ============================================================================
static unsigned long s_lastWifiCheck = 0;

void loop() {
    // Keep Wi-Fi alive
    if (millis() - s_lastWifiCheck > 30000UL) {
        s_lastWifiCheck = millis();
        wifi_ensure_connected();
    }

    // MQTT keepalive (+ init stat on each connect)
    if (WiFi.status() == WL_CONNECTED) {
        mqtt_loop();
    }

    // Service web server requests (POST /ports)
    web_server_handle_client();

    // Update OLED
    display_loop(mqtt_is_connected());

    delay(10);
}
