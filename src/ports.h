#pragma once
#include <Arduino.h>

// Latest COM port list pushed by the Windows companion script.
struct PortEntry {
    char port[12];       // "COM12"
    char desc[64];       // Full description; the display crops it
    char time[9];        // "14:32:05" (PC local time of connection)
    unsigned long seenMs; // millis() when this ESP first saw the port
};

// Replace the list from a JSON array: [{"port","desc","time"}, ...].
// Ports absent from the previous list are marked as new.
// Returns false if the body is not a valid JSON array.
bool ports_update_from_json(const String &body);

size_t           ports_count();
const PortEntry &ports_get(size_t i);

// True for PORTS_NEW_HIGHLIGHT_MS after the port first appeared.
bool ports_is_new(size_t i);

// True once at least one update arrived and the last one is recent.
bool ports_pc_online();

// Milliseconds since the last update, or -1 if none has arrived yet.
long ports_ms_since_update();
