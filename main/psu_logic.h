#pragma once

// When to switch the supply off by itself. Pure logic, no IDF: tested in main/test_host.
//
// "No ping reply" alone does not prove the host is off (a pulled cable looks the same), so the
// supply goes off only when all of this holds:
// - the host was seen up since the supply was last turned on or a wake was requested;
// - since then it has been silent for the whole delay, with the Ethernet link up all along.
// Link down, Ethernet powered down or any reply starts the count again.

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool armed;             // host seen up since the last wake
    int64_t quiet_since_ms; // start of the current silent period, -1 when there is none
} psu_auto_t;

void psu_auto_reset(psu_auto_t *a); // at start, on a wake request, and when the supply goes off
// Call about once a second. True when the supply should be turned off now.
bool psu_auto_step(psu_auto_t *a, int64_t now_ms, bool supply_on, bool link_up, bool host_up,
                   int64_t delay_ms);
// A silent period is being counted: Ethernet must stay powered until it ends.
bool psu_auto_pending(const psu_auto_t *a);

// What the output should be after a reset. saved_on: the record in RTC memory is intact and says on.
// lost_power: power-on, EN or brownout reset, where the pad was released and the host lost power.
bool psu_restore_on(bool saved_on, bool lost_power);
