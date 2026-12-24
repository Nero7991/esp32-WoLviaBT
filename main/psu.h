#pragma once

// ATX supply switch: PS_ON# (green wire) on GPIO4, open drain. Low = supply on, released = off.
// Wiring and its limits: docs/psu-control.md.

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define PSU_GPIO 4

// enabled false: the pin is left as an input (and released if an earlier boot was holding it).
// enabled true: restores the state from before a software reset; off after a power-on.
esp_err_t psu_init(bool enabled);
bool psu_enabled(void);
bool psu_is_on(void);
esp_err_t psu_set(bool on, const char *why);
// Level on the pin: with the supply off it reads 1 only when the pull-up in the supply is there.
int psu_pin_level(void);
// Time still to wait before turning on again, so that the 12 V rail has drained and the host sees
// a real power loss (its automatic power-on depends on it).
uint32_t psu_on_wait_ms(void);
