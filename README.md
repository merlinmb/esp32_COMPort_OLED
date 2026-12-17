# ESP32 Live COM Port Monitor

A desk companion that shows which Windows COM ports are connected, and when each one appeared, on a 128×64 monochrome OLED. A small Python script on the PC watches for COM port changes and posts the list to the ESP32 over Wi-Fi. The ESP32 therefore does not take up one of the COM ports it is monitoring.

```text
COM12 *NEW*         14:32 <- inverted for 15 s after plugging in
  usb-serial ch340
--------------------
COM5                11:15
  silicon labs cp210x usb <- full name sent, cropped to screen width
```

## Hardware

- Lolin / D1 Mini ESP32 (`esp32dev` board in PlatformIO)
- SH1106 128×64 I2C OLED (U8g2), SDA = GPIO21, SCL = GPIO22
- Optional snap case: see [3dmodel/README.txt](3dmodel/README.txt)

## Firmware

1. Copy `src/config.example.h` to `src/config.h` and set your Wi-Fi details, plus the MQTT broker if you use one. `config.h` is gitignored.
2. Build and upload with `pio run -e esp32dev --target upload`, or with PlatformIO in VS Code.
3. The OLED shows the IP address while it waits for the PC. The device is also reachable as `http://com-monitor.local/` through mDNS (`DEVICE_NAME`).

If Wi-Fi is unavailable, the device starts a setup access point (`WIFI_AP_SSID`).

### HTTP API

| Method | Path     | Purpose |
|--------|----------|---------|
| POST   | `/ports` | JSON array `[{"port":"COM12","desc":"USB-SERIAL CH340","time":"14:32:05"}, ...]`, newest first |
| GET    | `/`      | Dashboard: live port list, PC script / Wi-Fi / MQTT status (refreshes every 2 s) |
| GET    | `/api/status` | Device state and current port list as JSON (used by the dashboard) |

### Display behaviour

- Three ports fit on each screen. When more are connected, the pages rotate every `DISPLAY_PAGE_MS`.
- A port that was not in the previous list is shown inverted with `*NEW*` for `PORTS_NEW_HIGHLIGHT_MS`.
- If no update has arrived for `PORTS_STALE_MS` (the PC is asleep or the script has stopped), the screen goes back to the Wi-Fi/MQTT/IP status screen.
- The connection time comes from the PC, so the ESP32 does not need NTP.

### MQTT (optional)

With `MQTT_ENABLED 1`, the device publishes retained messages on each broker connect:

- `stat/<DEVICE_NAME>/status`: `online`, or `offline` through the Last Will
- `stat/<DEVICE_NAME>/init`: `{"value1":"<ip>","value2":"<mac>","value3":"<DEVICE_NAME>"}`

## Windows companion script

```bash
pip install -r windows/requirements.txt
pythonw windows/com_watcher.py http://com-monitor.local/ports
```

- The URL can be passed as an argument or set in `COM_MONITOR_URL`. It defaults to `http://com-monitor.local/ports`.
- The script polls every 0.5 s and posts whenever a port connects or disconnects. It also resends the full list every 30 s, so the display recovers after an ESP32 reboot.
- Bluetooth COM ports are skipped. To hide other ports, such as the ESP32's own USB serial port if it is powered from the same PC, add them to `EXCLUDE_PORTS`.

### Start the script at login

Run the following in PowerShell from the repository root. If it is refused, run PowerShell as administrator. It registers a Task Scheduler task that starts the script with `pythonw.exe`, so no console window appears, and restarts it if it crashes:

```powershell
$py  = (Get-Command pythonw).Source
$dir = (Resolve-Path .\windows).Path

$action   = New-ScheduledTaskAction -Execute $py -Argument "`"$dir\com_watcher.py`"" -WorkingDirectory $dir
$trigger  = New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries `
            -ExecutionTimeLimit ([TimeSpan]::Zero) -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1)

Register-ScheduledTask -TaskName "COM Port Monitor" -Action $action -Trigger $trigger -Settings $settings
```

- `-ExecutionTimeLimit ([TimeSpan]::Zero)` is required. Without it, Windows stops the task after 72 hours.
- To use an IP address instead of mDNS, add it to the argument: `"`"$dir\com_watcher.py`" http://192.168.1.x/ports"`.
- Start the task now with `Start-ScheduledTask "COM Port Monitor"`. Remove it with `Unregister-ScheduledTask "COM Port Monitor" -Confirm:$false`.
- The script has no window. To check that it is running, open the device's web page: the PC script status should show online.

A simpler alternative is a shortcut in the Startup folder (Win+R, `shell:startup`) whose target is `"<path to pythonw.exe>" "<repo>\windows\com_watcher.py"`. This does not restart the script if it crashes.
