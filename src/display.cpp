#include "display.h"
#include "config.h"
#include "ports.h"
#include <WiFi.h>
#include <U8g2lib.h>
#include <Wire.h>

static U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(
    U8G2_R0, U8X8_PIN_NONE, DISPLAY_SCL, DISPLAY_SDA);

static const size_t PORTS_PER_PAGE = 3;
static const uint8_t ENTRY_H = 21;
static const unsigned long REDRAW_MS = 250;

static unsigned long s_lastRedraw = 0;
static unsigned long s_lastPageFlip = 0;
static size_t s_page = 0;

// ---- status screen (no data from PC) -------------------------------------

static void draw_conn_row(uint8_t y, const char *label, bool ok, const char *detail)
{
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, y, label);
    if (ok)
        u8g2.drawDisc(25, y - 3, 3);
    else
        u8g2.drawCircle(25, y - 3, 3);
    u8g2.drawStr(32, y, detail);
}

static void draw_status(bool mqtt_ok)
{
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, 8, "COM MONITOR - waiting PC");
    u8g2.drawHLine(0, 10, 128);

    bool wifi_ok = WiFi.status() == WL_CONNECTED;
    bool ap_active = WiFi.getMode() == WIFI_AP_STA;
    String ssid = wifi_ok ? WiFi.SSID() : (ap_active ? String("AP ") + WIFI_AP_SSID : String("---"));
    String ip = wifi_ok ? WiFi.localIP().toString() : (ap_active ? WiFi.softAPIP().toString() : String("---"));

    draw_conn_row(23, "WIFI", wifi_ok, ssid.c_str());
    draw_conn_row(36, "MQTT", mqtt_ok, mqtt_ok ? "Connected" : "---");
    u8g2.drawStr(0, 49, "IP");
    u8g2.drawStr(32, 49, ip.c_str());
    u8g2.drawStr(0, 62, "POST /ports");
}

// ---- port list -----------------------------------------------------------

// Line 1: "COM12 14:32:05 *NEW*" (inverted while new), line 2: description
static void draw_entry(size_t i, uint8_t top)
{
    const PortEntry &e = ports_get(i);
    const bool fresh = ports_is_new(i);

    char line[24];
    snprintf(line, sizeof(line), "%-5s %s%s", e.port, e.time, fresh ? " *NEW*" : "");

    u8g2.setFont(u8g2_font_6x10_tf);
    if (fresh)
    {
        u8g2.drawBox(0, top, 128, 10);
        u8g2.setDrawColor(0);
    }
    u8g2.drawStr(0, top + 8, line);
    u8g2.setDrawColor(1);

    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, top + 17, e.desc);
}

static void draw_ports()
{
    const size_t n = ports_count();
    if (n == 0)
    {
        u8g2.setFont(u8g2_font_6x10_tf);
        u8g2.drawStr(22, 30, "No COM ports");
        u8g2.setFont(u8g2_font_5x7_tf);
        u8g2.drawStr(0, 62, WiFi.localIP().toString().c_str());
        return;
    }

    const size_t pages = (n + PORTS_PER_PAGE - 1) / PORTS_PER_PAGE;
    if (s_page >= pages)
        s_page = 0;

    const size_t first = s_page * PORTS_PER_PAGE;
    for (size_t k = 0; k < PORTS_PER_PAGE && first + k < n; k++)
    {
        const uint8_t top = k * ENTRY_H;
        draw_entry(first + k, top);
        if (k + 1 < PORTS_PER_PAGE && first + k + 1 < n)
            u8g2.drawHLine(0, top + 19, 128);
    }

    if (pages > 1)
    {
        char pg[8];
        snprintf(pg, sizeof(pg), "%u/%u", (unsigned)(s_page + 1), (unsigned)pages);
        u8g2.setFont(u8g2_font_5x7_tf);
        u8g2.drawStr(128 - u8g2.getStrWidth(pg), 62, pg);
    }
}

// ---- public API ----------------------------------------------------------

void display_init()
{
    u8g2.begin();
    display_boot_status("Starting...");
    Serial.println("[DISP] Init OK");
}

void display_boot_status(const char *status)
{
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_5x7_tf);
    u8g2.drawStr(0, 9, "COM PORT MONITOR");
    u8g2.drawHLine(0, 12, 128);
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 31, status);
    u8g2.sendBuffer();
}

void display_loop(bool mqtt_connected)
{
    const unsigned long now = millis();
    if (now - s_lastRedraw < REDRAW_MS)
        return;
    s_lastRedraw = now;

    if (now - s_lastPageFlip >= DISPLAY_PAGE_MS)
    {
        s_lastPageFlip = now;
        s_page++; // wrapped in draw_ports()
    }

    u8g2.clearBuffer();
    if (ports_pc_online())
        draw_ports();
    else
        draw_status(mqtt_connected);
    u8g2.sendBuffer();
}
