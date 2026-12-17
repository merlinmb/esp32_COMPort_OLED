#pragma once
#include <Arduino.h>

// Initialise MQTT (call once after WiFi is up).
void mqtt_init();

// Must be called every loop() iteration to maintain connection and process
// incoming messages.
void mqtt_loop();

// Returns true when connected to the broker.
bool mqtt_is_connected();

// Broadcast device details after a successful MQTT connection.
void mqttTransmitInitStat(String deviceName);
