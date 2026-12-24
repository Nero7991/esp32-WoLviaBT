# Supply control (PS_ON)

The board can switch the BC-250's ATX supply through PS_ON# (the green wire). A press then turns
the supply on, and the BC-250 boots because automatic power-on is enabled in its BIOS.

**Status, 2026-12-24:** tested with a BC-250 (wired MAC a8:a1:59:b2:0b:0a) and its ATX supply
(firmware ca68c89 and 1f6bb1b).

| Test | Result |
|---|---|
| `do=on` | Supply on, Ethernet link 5 s later, board sees the host up after 33 s |
| Software restart of the board while the host runs | Host stayed up: seen again 4.6 s after the board's boot, no link drop |
| `do=off` with the host not checkable | Refused without `force=1` |
| `do=reset` | Supply off for 5.04 s, link down 1 s after the cut, host up 37 s after the cut |
| On right after off (nothing on GPIO4) | Waits about 5 s |

**Not tested yet:** a PS press with supply control on, and automatic turn-off against a
real host (its logic is host-tested in `main/test_host`).

**Seen while wiring:** with 15k fitted by mistake in place of the 330R, the supply did not turn on:
GPIO4 could only pull PS_ON to about 2.1 V (calculated for a 10k pull-up).

After some restarts the board cannot be reached over Wi-Fi for a few minutes although it is running
and connected (about 3 minutes on 2026-12-24, also seen on 2026-11-25). Cause unknown. The supply is
not affected.

## Wiring

```
5VSB (purple) ----------------------> WT32-ETH01 5V
PS_ON (green) ---+---[330R]---------> GPIO4 (IO4)
                 |
               [15k]
                 |
GND (black) -----+------------------> GND
```

- An ATX supply pulls PS_ON up to 5 V. The ESP32 allows at most VDD + 0.3 V = 3.6 V on a pin, so
  the 15k divides the idle level to about 3.0 V. The supply reads above 2.0 V as off.
- 15k assumes a 10k pull-up inside the supply. Measure the open voltage `Voc` (stop if it is above
  5.25 V), then the voltage `V` with 10k from green to black. Pull-up = 10k x (Voc / V - 1). Use
  about 1.5 times that value.
- Before connecting GPIO4, check that green reads 2.7 to 3.3 V with the supply off, and that
  touching it to black through the 330R turns the supply on.
- Do not power the board from anywhere else: an unpowered ESP32 can pull PS_ON low.
- Never drive the pin high. The firmware uses it as open drain: low is on, released is off.

## Settings

On the setup page, group Power supply. All need a restart, which the page does.

| Setting | Default | |
|---|---|---|
| `psu_en` | off | Take control of GPIO4. Off leaves the pin as an input |
| `psu_auto` | off | Turn the supply off after the host shuts down |
| `psu_off_s` | 300 s | How long the host must be silent first |

## Turning on

A PS press, `POST /wol` or `POST /psu?do=on`. The magic packet still follows, for a host that was
shut down with the supply left on. After a turn-off the board waits at least 5 s before turning on
again, so that the 12 V rail can drain.

After a mains outage the supply stays off until a press.

## Turning off

Automatic turn-off needs all of these:

- the host was seen up since the last wake request (and since the board started);
- it has not answered for `psu_off_s`, with the Ethernet link up all that time. A pulled cable
  never counts as a shutdown. Ethernet stays powered while the count runs.

**A suspended host, a hung host, or one whose network is down with the link still up looks the same
as one that is off, and loses power.** So does a host left in the BIOS for longer than `psu_off_s`.
If the host's network port drops its link at shutdown, automatic turn-off never happens; the
`counting` field in the status JSON shows whether it is running.

## Hard reset

`POST /psu?do=reset` is for a hung host. It cuts the power at once, waits 5 s and turns it back on,
with no check of what the host is doing: unsaved data is lost. If the board itself loses power
during the 5 s, the supply stays off until a press.

## Board resets

Releasing the pin cuts the host's power, so the pin is latched while the supply is on (`gpio_hold_en`,
in the RTC domain). By design it stays low through software restarts: OTA, saving settings, a crash.
RTC memory records the state for the next boot.

It does not survive the EN pin, a brownout or a power loss. The supply then goes off and stays off.
A reset by the RTC watchdog also releases the pin; the board turns the supply back on when it
starts, and the host reboots.

Turning `psu_en` off releases the pin, so shut the host down first.
