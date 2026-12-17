#include "ports.h"
#include "config.h"
#include <ArduinoJson.h>

static PortEntry s_ports[PORTS_MAX];
static size_t s_count = 0;
static unsigned long s_lastUpdateMs = 0;
static bool s_everUpdated = false;

static void copy_str(char *dst, size_t n, const char *src)
{
    strlcpy(dst, src ? src : "", n);
}

bool ports_update_from_json(const String &body)
{
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc.is<JsonArray>())
        return false;

    PortEntry next[PORTS_MAX];
    size_t n = 0;
    const unsigned long now = millis();
    // The very first payload after boot is the PC's existing state, not new plugs
    const unsigned long freshSeen = s_everUpdated ? now : now - PORTS_NEW_HIGHLIGHT_MS;

    for (JsonObject o : doc.as<JsonArray>())
    {
        if (n >= PORTS_MAX)
            break;
        PortEntry &e = next[n++];
        copy_str(e.port, sizeof(e.port), o["port"]);
        copy_str(e.desc, sizeof(e.desc), o["desc"]);
        copy_str(e.time, sizeof(e.time), o["time"]);
        e.seenMs = freshSeen;
        for (size_t j = 0; j < s_count; j++)
        {
            if (strcmp(s_ports[j].port, e.port) == 0)
            {
                e.seenMs = s_ports[j].seenMs; // keep original first-seen
                break;
            }
        }
    }

    memcpy(s_ports, next, sizeof(PortEntry) * n);
    s_count = n;
    s_lastUpdateMs = now;
    s_everUpdated = true;
    Serial.printf("[PORTS] Update: %u port(s)\n", (unsigned)n);
    return true;
}

size_t ports_count() { return s_count; }

const PortEntry &ports_get(size_t i) { return s_ports[i]; }

bool ports_is_new(size_t i)
{
    return i < s_count && millis() - s_ports[i].seenMs < PORTS_NEW_HIGHLIGHT_MS;
}

bool ports_pc_online()
{
    return s_everUpdated && millis() - s_lastUpdateMs < PORTS_STALE_MS;
}

long ports_ms_since_update()
{
    return s_everUpdated ? (long)(millis() - s_lastUpdateMs) : -1;
}
