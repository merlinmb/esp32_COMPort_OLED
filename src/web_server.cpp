#include "web_server.h"
#include "config.h"
#include "ports.h"
#include "mqtt_handler.h"

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

static WebServer s_server(WEB_SERVER_PORT);

// Dashboard page; polls /api/status every 2 s
static const char PAGE_HTML[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>COM Port Monitor</title>
<style>
  :root {
    --bg: #0f172a; --surface: #1e293b; --border: #334155;
    --text: #e2e8f0; --muted: #94a3b8; --accent: #38bdf8;
    --green: #4ade80; --red: #f87171; --yellow: #facc15;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; }
  body { font-family: system-ui, sans-serif; background: var(--bg);
         color: var(--text); min-height: 100vh; padding: 1.5rem;
         max-width: 40rem; margin: 0 auto; }
  h1 { font-size: 1.4rem; font-weight: 700; color: var(--accent); margin-bottom: 1.5rem; }
  h2 { font-size: 1rem; font-weight: 600; color: var(--muted);
       text-transform: uppercase; letter-spacing: .05em; margin-bottom: .75rem; }
  .card { background: var(--surface); border: 1px solid var(--border);
          border-radius: .75rem; padding: 1.25rem; margin-bottom: 1rem; }
  .pill { display: inline-flex; align-items: center; gap: .35rem;
          font-size: .75rem; font-weight: 600; padding: .2rem .65rem; border-radius: 9999px; }
  .pill.ok   { background: #14532d; color: var(--green); }
  .pill.err  { background: #450a0a; color: var(--red); }
  .pill.warn { background: #422006; color: var(--yellow); }
  .dot { width: 7px; height: 7px; border-radius: 50%; background: currentColor; }
  .status-item { display: flex; align-items: center; justify-content: space-between;
                 padding: .2rem 0; }
  .status-label { font-size: .85rem; color: var(--muted); }
  .mono { font-family: monospace; font-size: .85rem; color: var(--accent); }
  .port-row { display: flex; align-items: center; justify-content: space-between;
              padding: .6rem .75rem; border-radius: .5rem; margin-bottom: .4rem;
              background: var(--bg); border: 1px solid var(--border); }
  .port-row.new { border-color: var(--yellow); }
  .port-name { font-weight: 700; font-family: monospace; font-size: 1rem; }
  .port-desc { font-size: .78rem; color: var(--muted); text-transform: lowercase; }
  .port-time { font-family: monospace; font-size: .85rem; color: var(--muted); }
  .empty { color: var(--muted); font-size: .9rem; }
  footer { margin-top: 2rem; text-align: center; font-size: .72rem; color: var(--border); }
</style>
</head>
<body>

<h1>COM Port Monitor</h1>

<div class="card">
  <h2>Connected ports</h2>
  <div id="ports"><p class="empty">Loading...</p></div>
</div>

<div class="card">
  <h2>Status</h2>
  <div class="status-item"><span class="status-label">PC script</span><span id="pill-pc"></span></div>
  <div class="status-item"><span class="status-label">Wi-Fi</span><span id="pill-wifi"></span></div>
  <div class="status-item"><span class="status-label">MQTT</span><span id="pill-mqtt"></span></div>
  <div class="status-item"><span class="status-label">IP address</span><span class="mono" id="val-ip">...</span></div>
  <div class="status-item"><span class="status-label">Host name</span><span class="mono" id="val-host">...</span></div>
  <div class="status-item"><span class="status-label">Uptime</span><span class="mono" id="val-uptime">...</span></div>
</div>

<footer>Updates are pushed by windows/com_watcher.py to POST /ports</footer>

<script>
function pill(el, cls, text) {
  el.className = 'pill ' + cls;
  el.innerHTML = '<span class="dot"></span>';
  el.appendChild(document.createTextNode(text));
}
function dur(s) {
  if (s < 60) return s + 's';
  if (s < 3600) return Math.floor(s / 60) + 'm ' + (s % 60) + 's';
  return Math.floor(s / 3600) + 'h ' + Math.floor(s % 3600 / 60) + 'm';
}
function el(tag, cls, text) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text !== undefined) e.textContent = text;
  return e;
}
function render(d) {
  const list = document.getElementById('ports');
  list.replaceChildren();
  if (!d.ports.length) list.appendChild(el('p', 'empty', 'No COM ports connected'));
  d.ports.forEach(p => {
    const row = el('div', 'port-row' + (p.new ? ' new' : ''));
    const left = el('div');
    left.appendChild(el('div', 'port-name', p.port));
    left.appendChild(el('div', 'port-desc', p.desc));
    const right = el('div');
    if (p.new) { const b = el('span'); pill(b, 'warn', 'NEW'); right.appendChild(b); right.append(' '); }
    right.appendChild(el('span', 'port-time', p.time.slice(0, 5)));
    row.appendChild(left); row.appendChild(right);
    list.appendChild(row);
  });

  const pc = document.getElementById('pill-pc');
  if (d.last_update_s === null) pill(pc, 'err', 'Never seen');
  else pill(pc, d.pc_online ? 'ok' : 'warn', (d.pc_online ? 'Online' : 'Stale') + ' - ' + dur(d.last_update_s) + ' ago');

  const wifi = document.getElementById('pill-wifi');
  if (d.wifi.connected) pill(wifi, 'ok', d.wifi.ssid + ' (' + d.wifi.rssi + ' dBm)');
  else pill(wifi, d.wifi.ap ? 'warn' : 'err', d.wifi.ap ? 'Setup AP active' : 'Disconnected');

  const mqtt = document.getElementById('pill-mqtt');
  if (!d.mqtt.enabled) pill(mqtt, 'warn', 'Disabled');
  else pill(mqtt, d.mqtt.connected ? 'ok' : 'err', d.mqtt.connected ? 'Connected' : 'Disconnected');

  document.getElementById('val-ip').textContent = d.wifi.ip;
  document.getElementById('val-host').textContent = d.host + '.local';
  document.getElementById('val-uptime').textContent = dur(d.uptime_s);
}
function refresh() {
  fetch('/api/status').then(r => r.json()).then(render).catch(() => {});
}
refresh();
setInterval(refresh, 2000);
</script>
</body>
</html>
)rawhtml";

// POST /ports — body is the JSON array sent by com_watcher.py
static void handle_post_ports()
{
    if (!s_server.hasArg("plain"))
    {
        s_server.send(400, "text/plain", "missing body");
        return;
    }
    if (!ports_update_from_json(s_server.arg("plain")))
    {
        s_server.send(400, "text/plain", "expected JSON array");
        return;
    }
    s_server.send(200, "text/plain", "ok");
}

static void handle_root()
{
    s_server.send_P(200, "text/html", PAGE_HTML);
}

// GET /api/status — device state and current port list for the dashboard
static void handle_status()
{
    JsonDocument doc;

    const long sinceMs = ports_ms_since_update();
    doc["pc_online"] = ports_pc_online();
    if (sinceMs < 0)
        doc["last_update_s"] = nullptr;
    else
        doc["last_update_s"] = sinceMs / 1000;

    const bool wifiOk = WiFi.status() == WL_CONNECTED;
    const bool apActive = WiFi.getMode() == WIFI_AP_STA;
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["connected"] = wifiOk;
    wifi["ap"] = apActive;
    wifi["ssid"] = wifiOk ? WiFi.SSID() : String("");
    wifi["rssi"] = wifiOk ? WiFi.RSSI() : 0;
    wifi["ip"] = wifiOk ? WiFi.localIP().toString()
                        : (apActive ? WiFi.softAPIP().toString() : String("---"));

    JsonObject mqtt = doc["mqtt"].to<JsonObject>();
    mqtt["enabled"] = (bool)MQTT_ENABLED;
    mqtt["connected"] = mqtt_is_connected();

    doc["host"] = DEVICE_NAME;
    doc["uptime_s"] = millis() / 1000;

    JsonArray arr = doc["ports"].to<JsonArray>();
    for (size_t i = 0; i < ports_count(); i++)
    {
        const PortEntry &e = ports_get(i);
        JsonObject o = arr.add<JsonObject>();
        o["port"] = e.port;
        o["desc"] = e.desc;
        o["time"] = e.time;
        o["new"] = ports_is_new(i);
    }

    String out;
    serializeJson(doc, out);
    s_server.send(200, "application/json", out);
}

void web_server_init()
{
    s_server.on("/", HTTP_GET, handle_root);
    s_server.on("/api/status", HTTP_GET, handle_status);
    s_server.on("/ports", HTTP_POST, handle_post_ports);
    s_server.begin();
    Serial.printf("[WEB] Listening on port %d\n", WEB_SERVER_PORT);
}

void web_server_handle_client()
{
    s_server.handleClient();
}
