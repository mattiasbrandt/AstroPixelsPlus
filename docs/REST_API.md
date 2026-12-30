# REST API Integration Guide

This document provides practical examples for integrating AstroPixelsPlus with home automation systems via REST API.

## Overview

AstroPixelsPlus exposes a REST API for controlling dome functions programmatically.

**Base URL:** `http://<astropixels-ip>/api/`

```bash
curl http://192.168.4.1/api/state
```

---

## Core Control Endpoints

### System State

#### GET /api/state

Returns current system state including panel positions, active effects, and system status.

**Use Case:** Monitor current dome state before sending commands

```bash
curl http://192.168.1.100/api/state
```

**Response:**
```json
{
  "panels": {...},
  "holos": {...},
  "logics": {...},
  "system": {...}
}
```

---

### Command Execution

#### POST /api/cmd

Execute any Marcduino command via HTTP POST.

**Parameters:**
- `cmd` - The Marcduino command string

**Use Cases:**

```bash
# Open all panels
curl -X POST http://192.168.1.100/api/cmd \
  -d "cmd=:OP00"

# Close all panels
curl -X POST http://192.168.1.100/api/cmd \
  -d "cmd=:CL00"

# Trigger scream sequence
curl -X POST http://192.168.1.100/api/cmd \
  -d "cmd=:SE01"

# Set logics to red alert
curl -X POST http://192.168.1.100/api/cmd \
  -d "cmd=@0T5"

# All logics normal
curl -X POST http://192.168.1.100/api/cmd \
  -d "cmd=@0T1"
```

---

### Sleep Mode Control

#### POST /api/sleep

Enter sleep mode (quiet state with minimal activity).

**Use Case:** Put R2 in quiet mode when not on display

```bash
# Enter sleep mode
curl -X POST http://192.168.1.100/api/sleep
```

#### POST /api/wake

Wake from sleep mode and restore active state.

**Use Case:** Activate R2 for display or interaction

```bash
# Wake up
curl -X POST http://192.168.1.100/api/wake
```

---

### Health & Diagnostics

#### GET /api/health

Quick health check with system status.

**Use Case:** Monitoring system health in automation dashboards

```bash
curl http://192.168.1.100/api/health
```

**Response:**
```json
{
  "status": "ok",
  "free_heap": 45000,
  "min_free_heap": 42000,
  "wifi_rssi": -45,
  "i2c_errors": 0
}
```

The response also reports command and serial link health. All counters start at boot:

| Field | Meaning |
|---|---|
| `cmd_queue.queue_full_count` | Commands dropped because the queue was full |
| `body_link.uart.baud` | Rate Serial2 was opened with (0 = not opened) |
| `body_link.uart.rx_bytes`, `rx_lines` | Traffic read by the body link (stays 0 with the body link disabled) |
| `body_link.uart.rejected_lines` | Lines discarded for being over 64 bytes or containing a NUL |
| `body_link.uart.max_backlog` | Most bytes found waiting at once; the receive buffer holds 256 |
| `body_link.uart.frame_errors`, `parity_errors`, `breaks` | Errors on the wire: baud mismatch, noise, disconnects |
| `body_link.uart.fifo_overflows`, `buffer_full` | Bytes lost because the firmware read too late |
| `loop.max_gap_ms`, `max_gap_at_ms` | Longest time between two main loop passes, and the uptime when it happened. Sound module start-up is not counted |

A command endpoint answers HTTP 503 when the command was not accepted, for example
because the queue is full. The command did not run; send it again.

#### GET /api/diag/i2c

I2C bus diagnostics and device scan.

```bash
# Quick scan
curl http://192.168.1.100/api/diag/i2c

# Force full scan
curl http://192.168.1.100/api/diag/i2c?force=1
```

---

## Wiring Commissioning

These endpoints support build/rewire-time servo commissioning. They are not
operational movement commands.

### GET /api/panels/config

Returns panel servo slot wiring for the panel PCA9685 board at `0x40`.

```bash
curl http://192.168.1.100/api/panels/config
```

### POST /api/panels/config

Saves and live-applies panel slot routing. Successful saves return
`reboot_required:false`. The request body must include all 13 panel slots; this
example is abbreviated for readability.

```bash
curl -X POST http://192.168.1.100/api/panels/config \
  -H "Content-Type: application/json" \
  -d '{"slots":[{"index":0,"channel":0,"active":true}]}'
```

### GET /api/holos/config

Returns holo servo slot wiring for the holo PCA9685 board at `0x41`.

```bash
curl http://192.168.1.100/api/holos/config
```

### POST /api/holos/config

Saves and live-applies holo slot routing. Successful saves return
`reboot_required:false`. The request body must include all 6 holo slots; this
example is abbreviated for readability.

```bash
curl -X POST http://192.168.1.100/api/holos/config \
  -H "Content-Type: application/json" \
  -d '{"slots":[{"index":0,"channel":0,"active":true}]}'
```

Successful save response:

```json
{
  "ok": true,
  "applied": true,
  "reboot_required": false
}
```

### POST /api/servo/test

Starts a raw servo test on one physical channel. Panel tests hold open; holo
tests sweep until stopped. Starting a new test on the same board auto-stops the
previous one.

```bash
curl -X POST http://192.168.1.100/api/servo/test \
  -H "Content-Type: application/json" \
  -d '{"board":"panels","channel":0}'
```

### POST /api/servo/stop

Stops the active raw servo test on a board. Stop is idempotent.

```bash
curl -X POST http://192.168.1.100/api/servo/stop \
  -H "Content-Type: application/json" \
  -d '{"board":"panels"}'
```

---

## Dome Layout & Element Status

### GET /api/dome/layout

Returns the editor-facing dome layout model composed from the selected dome
layout template, live runtime state, and persisted operator element status. The
selected template is either the immutable bundled MK4 fallback or an installed
custom display template.

```bash
curl http://192.168.1.100/api/dome/layout
```

The response includes stable element IDs, labels, aliases, geometry, render
order, commandability, panel kind, and advisory availability fields. It does not
include Marcduino command strings, servo slots, PCA9685 channels, or hardware bus
details.

```json
{
  "schema_revision": 1,
  "template_id": "mr-baddeley-complex-dome-mk4",
  "template_name": "Mr Baddeley Complex Dome MK4",
  "template_revision": 1,
  "model": "MK4",
  "source": "AstroPixelsPlus data/panels.html",
  "layout_source": "bundled",
  "coordinate_space": { "viewBox": "0 0 480 480" },
  "runtime_state_ts": 123456,
  "elements": [
    {
      "id": "PP3",
      "label": "PP3",
      "element_type": "panel",
      "panel_kind": "pie",
      "mounted_on": null,
      "in_layout": true,
      "commandable": true,
      "active": false,
      "disabled": true,
      "disabled_reason": "Upper pie linkage binding",
      "aliases": [],
      "capabilities": ["open", "close", "flutter"],
      "render_order": 180,
      "geometry": {
        "type": "svg_path",
        "d": "M 279.9,166.2 A 80,80 0 0 1 270.3,178.6 L 246.2,160.7 A 50,50 0 0 0 252.2,152.9 Z"
      },
      "label_anchor": { "x": 301.8, "y": 158.9 },
      "callout": {
        "x": 301.8,
        "y": 158.9,
        "r": 10.0,
        "connector_to": { "x": 266.1, "y": 156.6 }
      }
    }
  ]
}
```

If operator status storage cannot be read, `disabled` fails closed as `true`
with `disabled_reason:"status unavailable"` so consumers do not accidentally
author movement for an element whose suppression state is unknown.

### GET /api/dome/layout-template

Returns the current template selection and installed custom-template status.

```bash
curl http://192.168.1.100/api/dome/layout-template
```

### POST /api/dome/layout-template

Installs a validated custom display template JSON into SPIFFS and selects it.
The firmware rejects templates that omit known identities, use an unsupported
schema, define runtime fields, or leak backend details such as command strings,
slots, channels, buses, or targets. The bundled MK4 template remains available
for rollback.

```bash
curl -X POST http://192.168.1.100/api/dome/layout-template \
  -H "Content-Type: application/json" \
  --data-binary @templates/dome-layouts/my-layout.json
```

### POST /api/dome/layout-template/select

Switches between the installed custom template and bundled MK4.

```bash
curl -X POST http://192.168.1.100/api/dome/layout-template/select \
  -H "Content-Type: application/json" \
  -d '{"source":"bundled"}'
```

### DELETE /api/dome/layout-template

Deletes the installed custom template and rolls `/api/dome/layout` back to the
bundled MK4 template.

```bash
curl -X DELETE http://192.168.1.100/api/dome/layout-template
```

### GET /api/dome/element-status

Returns persisted operator status for every known layout element.

```bash
curl http://192.168.1.100/api/dome/element-status
```

### POST /api/dome/element-status

Persists disabled flags and optional short reasons. Status changes take effect
immediately and survive reboot.

For panel elements, `disabled:true` is a runtime safety interlock: the dome still
accepts raw Marcduino/`DM:*` commands for compatibility, but the disabled panel's
servo slot is removed from `ServoDispatch` routing and its PWM output is cut, so
movement commands no-op for that slot. If operator status storage cannot be read,
panel servo routing fails closed.

```bash
curl -X POST http://192.168.1.100/api/dome/element-status \
  -H "Content-Type: application/json" \
  -d '{"elements":[{"id":"PP3","disabled":true,"disabled_reason":"Upper pie linkage binding"}]}'
```

To clear a disabled flag:

```bash
curl -X POST http://192.168.1.100/api/dome/element-status \
  -H "Content-Type: application/json" \
  -d '{"elements":[{"id":"PP3","disabled":false}]}'
```

---

## System, Preferences & Uploads

### GET /api/logs

Returns the in-memory log ring buffer, oldest line first.

```json
{"lines":["[WS] Client #1 connected from 192.168.4.2", "..."]}
```

### GET /api/pref?keys=k1,k2

Reads stored preferences. Every key must be on the firmware allowlist
(`isAllowedPrefKey` in `AsyncWebInterface.h`), otherwise the whole request
fails with `400 {"error":"invalid key"}`. Boolean keys come back as JSON
booleans, integer keys as numbers, everything else as strings.

```bash
curl 'http://192.168.4.1/api/pref?keys=wifi,ssid,mvolume'
```

### POST /api/pref

Form fields: `key`, `val`, optional `reboot=1` (reboots 500 ms after the reply).

- Key must be 1-16 characters and on the allowlist (`400 {"error":"key not allowed"}`).
- Value length limit is 16 characters, except `ssid`/`rhost` (32), `pass`/`rsecret` (64), `dname` (24), `bodypeerip` (15).
- Integer keys reject non-integer values (`400 {"error":"invalid integer value"}`).
- `key=_clear` clears **all** preferences (factory reset of settings).

```bash
curl -X POST http://192.168.4.1/api/pref -d 'key=mvolume&val=20'
```

### POST /api/reboot

Replies `{"ok":true,"msg":"rebooting"}` and restarts the controller.

### POST /api/panelcal/reset

Removes stored open/close calibration (`soNN`/`scNN` keys) for the panel
servos in a panel target group, so they fall back to defaults.

Form fields: `target` (two digits, `00`-`15`, same target numbering as the `:MV`/`#SO`/`#SC` calibration commands),
optional `reboot` (`1`/`true` by default; send `0` to skip the reboot).

```json
{"ok":true,"target":"00","matched_servos":10,"removed_keys":20,"rebooting":true}
```

### POST /upload/firmware and POST /upload/filesystem

Multipart HTTP OTA. The file field is named `firmware` or `filesystem`
respectively. Use the Makefile wrappers, which build and run the gate first:

```bash
make ota OTA_IP=astropixelsplus.local
make uploadfs OTA_IP=astropixelsplus.local
```

### WebSocket /ws

- **Server → client:** JSON messages `{"type":"state","data":{...}}` (sent on
  connect and on change), `{"type":"health","data":{...}}`,
  `{"type":"log","line":"..."}`, `{"type":"ota","progress":0.42}`.
- **Client → server:** a single text frame holding one Marcduino command
  (printable ASCII, max 63 characters). It goes through the same ingress as
  `/api/cmd`.

---

## Optional Gadget Endpoints

These routes exist **only** in builds where the matching gadget is compiled in
(`platformio.ini` build flag set to 1). The default build disables all four,
so they return 404. The commands are ReelTwo `CommandEvent` commands and are
sent internally with the `@AP` prefix.

CB/DP values use ReelTwo's `selectEffect` encoding, sequence × 10000 + speed × 100 + seconds: flicker is sequence 2, disable is sequence 1, speed 0, so a 6-second flicker is `CB20006`.

| Route | Build flag | Form fields | Command sent |
|-------|-----------|-------------|--------------|
| `POST /api/smoke` | `AP_ENABLE_BADMOTIVATOR` | `state=on\|off` | `BMON` / `BMOFF` |
| `POST /api/fire` | `AP_ENABLE_FIRESTRIP` | `state=on\|off` | `FS11000` / `FSOFF` |
| `GET /api/cbi` | `AP_ENABLE_CBI` | — | none; always `{"ok":true,"state":"unknown"}` |
| `POST /api/cbi` | `AP_ENABLE_CBI` | `action=flicker\|disable`, optional `duration` (1-99 s; default 6 / 8) | `CB200<dd>` / `CB100<dd>` |
| `GET /api/datapanel` | `AP_ENABLE_DATAPANEL` | — | none; always `{"ok":true,"state":"unknown"}` |
| `POST /api/datapanel` | `AP_ENABLE_DATAPANEL` | `action=flicker\|disable`, optional `duration` (1-99 s; default 6 / 8) | `DP200<dd>` / `DP100<dd>` |

---

## Sequence & Effect Control

### Triggering Sequences

Use `/api/cmd` endpoint with sequence commands:

```bash
# Scream sequence
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE01"

# Wave sequence
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE02"

# Quiet mode (sleep)
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE10"

# Awake mode
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE11"

# March sequence
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE51"
```

### Common Sequences

| Command | Effect |
|---------|--------|
| `:SE00` | Stop all sequences |
| `:SE01` | Scream |
| `:SE02` | Wave |
| `:SE10` | Quiet mode (sound stopped, holos idle, no panel motion) |
| `:SE11` | Full awake |
| `:SE51` | Panel march |

---

## Light & Display Control

### Logic Displays

```bash
# All logics normal
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T1"

# All logics red alert
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T5"

# All logics flash
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T2"

# Lights out
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T15"
```

### Holo Projectors

```bash
# All holos on
curl -X POST http://192.168.1.100/api/cmd -d "cmd=*ON00"

# All holos off
curl -X POST http://192.168.1.100/api/cmd -d "cmd=*OF00"

# Reset holos
curl -X POST http://192.168.1.100/api/cmd -d "cmd=*ST00"
```

---

## Panel Control

### Basic Panel Commands

```bash
# Open all panels
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:OP00"

# Close all panels
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:CL00"

# Flutter all panels
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:OF00"

# Open specific panel group
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:OP01"
```

### Panel Sequences

```bash
# Marching ants effect
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE55"

# Wave goodbye
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE58"
```

---

## Automation Scenarios

### Scene: R2 Active Display

```bash
# Wake up
curl -X POST http://192.168.1.100/api/wake

# Open panels with march sequence
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:SE51"

# Logics normal
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T1"
```

### Scene: R2 Quiet/Standby

```bash
# Enter sleep mode
curl -X POST http://192.168.1.100/api/sleep

# Or manually:
# Close panels
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:CL00"
# Lights out
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T15"
```

### Scene: Photo Opportunity

```bash
# Open panels
curl -X POST http://192.168.1.100/api/cmd -d "cmd=:OP00"

# Logics red alert for drama
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T5"

# Or flash mode for attention
curl -X POST http://192.168.1.100/api/cmd -d "cmd=@0T2"
```

---

## Integration Examples

### Home Assistant RESTful Command

```yaml
# configuration.yaml
rest_command:
  r2_wake:
    url: "http://192.168.1.100/api/wake"
    method: POST
    
  r2_sleep:
    url: "http://192.168.1.100/api/sleep"
    method: POST
    
  r2_cmd:
    url: "http://192.168.1.100/api/cmd"
    method: POST
    payload: 'cmd={{ command }}'
    content_type: "application/x-www-form-urlencoded"
```

### Node-RED Flow

```javascript
// HTTP Request node
// Method: POST
// URL: http://192.168.1.100/api/cmd
// Payload: cmd=:OP00
```

### Generic HTTP Client

All examples use standard HTTP POST with form-encoded data:

```
Content-Type: application/x-www-form-urlencoded

Body: cmd=:OP00
```

---

## Error Handling

**Common Responses:**

```json
// Success
{"ok":true}

// Sleep mode blocked command
{"error":"sleeping","hint":"POST /api/wake"}

// Invalid command (no effect, no error for silent failures)
```

---

## Notes

- Commands are processed asynchronously
- Panel movements take time (100-500ms depending on easing)
- Sleep mode blocks most commands (except wake)
- All commands support the standard Marcduino syntax
- For complete command reference, see [COMMANDS.md](./COMMANDS.md)

---

## Rate Limiting

No explicit rate limiting, but avoid:
- Sending commands more than every 100ms
- Rapidly toggling sleep/wake
- Multiple simultaneous panel sequences

---

## Security

- HTTPS not supported on ESP32 AsyncWebServer; this API is intended for home LAN use only
- Default WiFi password should be changed

---

*For hardware wiring and setup, see [SETUP.md](./SETUP.md) and [HARDWARE_WIRING.md](./HARDWARE_WIRING.md)*
