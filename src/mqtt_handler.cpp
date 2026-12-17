#include "mqtt_handler.h"
#include "config.h"

#include <WiFi.h>
#include <PubSubClient.h>

static WiFiClient s_wifiClient;
static PubSubClient s_mqtt(s_wifiClient);

static unsigned long s_lastConnectMs = 0;

// ---- helpers ------------------------------------------------------------

static void mqttPublishStat(String deviceName, String topicPostFix, String value, bool retain)
{
    String topic = "stat/" + deviceName + "/" + topicPostFix;
    s_mqtt.publish(topic.c_str(), value.c_str(), retain);
}

static bool do_connect()
{
    Serial.print("[MQTT] Connecting to ");
    Serial.print(MQTT_BROKER);
    Serial.print("...");
    // Last Will: broker flips the retained status to "offline" if we drop
    if (s_mqtt.connect(MQTT_CLIENT_ID, "stat/" DEVICE_NAME "/status", 0, true, "offline"))
    {
        Serial.println(" OK");
        // Publish an online retained status message
        s_mqtt.publish("stat/" DEVICE_NAME "/status", "online", true);
        mqttTransmitInitStat(DEVICE_NAME);
        return true;
    }
    Serial.printf(" FAILED rc=%d\n", s_mqtt.state());
    return false;
}

// ============================================================================
//  Public API
// ============================================================================

void mqtt_init()
{
    if (!MQTT_ENABLED)
        return;

    s_mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    s_mqtt.setKeepAlive(60);
    // Bound how long an unreachable broker can stall loop()
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    s_wifiClient.setConnectionTimeout(1500);
#else
    s_wifiClient.setTimeout(2); // core 2.x: seconds, also bounds connect()
#endif
    s_mqtt.setSocketTimeout(2);
    Serial.println("[MQTT] Configured");
}

void mqtt_loop()
{
    if (!MQTT_ENABLED)
        return;

    if (!s_mqtt.connected())
    {
        unsigned long now = millis();
        if (now - s_lastConnectMs > 10000UL)
        { // retry every 10 s
            s_lastConnectMs = now;
            do_connect();
        }
    }
    else
    {
        s_mqtt.loop();
    }
}

bool mqtt_is_connected()
{
    return MQTT_ENABLED && s_mqtt.connected();
}

void mqttTransmitInitStat(String deviceName)
{
    if (!MQTT_ENABLED)
        return;

    mqttPublishStat(deviceName, "init", "{\"value1\":\"" + WiFi.localIP().toString() + "\",\"value2\":\"" + WiFi.macAddress() + "\",\"value3\":\"" + deviceName + "\"}", true);
}
