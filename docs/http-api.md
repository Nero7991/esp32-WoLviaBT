# HTTP API

The board serves HTTP on port 80, over both Wi-Fi and the Ethernet cable (IPv6 link-local, e.g.
`http://[fe80::...%25enp4s0]/` from the host).

**Auth:** endpoints marked "admin" use HTTP Basic auth: user `admin`, password = the admin
password from the setup page. A board with no admin password yet accepts requests without auth.

## Status

| Method | Path | Auth | |
|---|---|---|---|
| GET | `/` | none | Status JSON |
| GET | `/api/power` | none | PM locks, light-sleep blockers, time per CPU mode, power counters. Needs the optional esp-power component |

Fields in the status JSON:

| Field | Meaning |
|---|---|
| `version`, `partition` | Firmware version and running OTA slot |
| `ip` | Wi-Fi address |
| `eth_link`, `eth_power` | Ethernet link state and power state (`on`, `off`, `probe`) |
| `wol_target` | Host wired MAC the magic packet is sent to |
| `uptime_s` | Seconds since boot |
| `setup` | Why the board is in setup mode, or empty |
| `psu` | `null` when supply control is off. Otherwise `on`, `pin` (level on GPIO4), `auto_off` (setting) and `counting` (host silent, turn-off pending) |
| `recover` | Power-cycle counter and the last 8 reset reasons: 1 power-on, 3 software restart, 4 panic, 9 brownout |
| `bt` | Bluetooth state: `bd_addr`, `pad`, `mode`, `scanning`, `host_up`, `presses` and the counters |

## Setup

These come from esp-bringup.

| Method | Path | Auth | |
|---|---|---|---|
| GET | `/setup` | none | The setup page |
| GET | `/api/setup` | admin | Every setting (secrets are never returned) and the mode |
| POST | `/api/setup` | admin | Body `{"values":{"key":"value",...},"reboot":true}`. All values are validated first; nothing is saved unless all are valid |
| GET | `/api/setup/scan` | admin | Nearby Wi-Fi networks |
| POST | `/api/setup/action?do=reboot` | admin | Restart |
| POST | `/api/setup/action?do=bringup` | admin | Restart into setup mode |
| POST | `/api/setup/detect?key=bt_pad&do=start` | admin | Start Detect |
| POST | `/api/setup/detect?key=bt_pad&do=stop` | admin | Stop Detect |
| GET | `/api/setup/detect?key=bt_pad` | admin | Candidates found so far |

## Wake

| Method | Path | Auth | |
|---|---|---|---|
| POST | `/wol` | admin | Send the magic packet. If Ethernet is powered down, it powers up first and replies before sending |
| POST | `/wol?mac=aa:bb:cc:dd:ee:ff` | admin | Store the target MAC (same as the setup field) |

With supply control enabled, `POST /wol` turns the supply on first.

## Supply (PS_ON)

Works only with `psu_en` set, see [psu-control.md](psu-control.md).

| Method | Path | Auth | |
|---|---|---|---|
| POST | `/psu?do=on` | admin | Same as a wake request |
| POST | `/psu?do=off` | admin | Release PS_ON. Answers 409 unless the host has been silent for 60 s with the cable link up |
| POST | `/psu?do=reset` | admin | Hard reset: cuts the power at once whatever the host is doing, waits 5 s, turns it back on. No `force` needed. If the supply was off, it only turns on |
| POST | `/psu?do=off&force=1` | admin | Release PS_ON whatever the host is doing. This cuts its power |

## MCP

`POST /mcp` (admin) is a [Model Context Protocol](https://modelcontextprotocol.io) server on the
board itself: Streamable HTTP, stateless, JSON answers, no event stream. Requests with an `Origin`
header (web pages) get 403.

| Tool | Effect |
|---|---|
| `status` | The status JSON above |
| `power_on` | Same as `POST /psu?do=on`; without supply control it sends the magic packet only |
| `power_off` | Same as `POST /psu?do=off`. Argument `force` (true or false) |
| `hard_reset` | Same as `POST /psu?do=reset` |

To add it to Claude Code (the password ends up in Claude's settings file):

```
claude mcp add --transport http --scope user bc250-power http://<board>/mcp \
  --header "Authorization: Basic $(printf 'admin:<pw>' | base64)"
```

Any client with this password can cut the host's power.

## Bluetooth (experiments)

`POST /bt` (admin) takes any combination of:

| Parameter | Effect | Stored |
|---|---|---|
| `host=..`, `pad=..` | Addresses. A new host address restarts the board, because its Bluetooth address is fixed at init | yes |
| `mode=reject\|silent\|accept\|probe` | How the board answers the pad's page. `probe` is for measurement only | yes |
| `scan=auto\|on\|off` | Page scan policy | yes |
| `lk=<32 hex>` | Link key for the pad, as in BlueZ's info file. Never echoed | yes |
| `handover=<s>\|off`, `method=detach\|reset\|radio` | Drop a held pad automatically after the host comes up | yes |
| `drop=detach[&reason=hex]\|reset\|radio\|l2cap` | Let go of a held pad now | no |
| `radio=on` | Re-enable the radio after `drop=radio` | no |
| `role=central\|peripheral` | Role requested when accepting | no |
| `reject_reason=<hex>` | Reason used by reject mode, default 0F | no |
| `cutoff=0..6` | Accept-mode measurement stage, see `main/bt_wake.h` | no |

## OTA

| Method | Path | Auth | |
|---|---|---|---|
| POST | `/ota` | admin | Upload a firmware image. A new image must get an IP address within 120 s, or the bootloader rolls back |
