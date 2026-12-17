#pragma once
#include <Arduino.h>

void display_init();
void display_boot_status(const char *status);
void display_loop(bool mqtt_connected);
