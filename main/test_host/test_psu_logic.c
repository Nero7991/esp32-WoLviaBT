#include <stdio.h>
#include "psu_logic.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); s_fail++; } } while (0)

#define DELAY 300000

// Run one step a second; returns the time of the first "off", or -1.
static int64_t run(psu_auto_t *a, int64_t from, int64_t to, bool on, bool link, bool up)
{
    for (int64_t t = from; t < to; t += 1000) {
        if (psu_auto_step(a, t, on, link, up, DELAY)) {
            return t;
        }
    }
    return -1;
}

static void shutdown_turns_off_after_delay(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    CHECK(run(&a, 0, 60000, true, true, true) == -1);
    CHECK(!psu_auto_pending(&a));
    CHECK(run(&a, 60000, 1000000, true, true, false) == 60000 + DELAY);
    CHECK(psu_auto_pending(&a));
}

static void never_seen_host_stays_on(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    CHECK(run(&a, 0, 10 * DELAY, true, true, false) == -1);
    CHECK(!psu_auto_pending(&a));
}

static void pulled_cable_stays_on(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    run(&a, 0, 10000, true, true, true);
    CHECK(run(&a, 10000, 10 * DELAY, true, false, false) == -1);
    CHECK(!psu_auto_pending(&a));
}

static void link_drop_restarts_count(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    run(&a, 0, 10000, true, true, true);
    CHECK(run(&a, 10000, 200000, true, true, false) == -1);
    CHECK(run(&a, 200000, 201000, true, false, false) == -1);
    CHECK(run(&a, 201000, 1000000, true, true, false) == 201000 + DELAY);
}

static void reboot_stays_on(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    run(&a, 0, 10000, true, true, true);
    CHECK(run(&a, 10000, 100000, true, true, false) == -1);
    CHECK(run(&a, 100000, 110000, true, true, true) == -1);
    CHECK(!psu_auto_pending(&a));
    CHECK(run(&a, 110000, 1000000, true, true, false) == 110000 + DELAY);
}

// A press just before the delay runs out: the host is booting and must not lose power.
static void wake_request_cancels(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    run(&a, 0, 10000, true, true, true);
    CHECK(run(&a, 10000, 10000 + DELAY - 1000, true, true, false) == -1);
    psu_auto_reset(&a);
    CHECK(run(&a, 10000 + DELAY - 1000, 10 * DELAY, true, true, false) == -1);
}

static void supply_off_does_nothing(void)
{
    psu_auto_t a;
    psu_auto_reset(&a);
    run(&a, 0, 10000, true, true, true);
    CHECK(run(&a, 10000, 10 * DELAY, false, true, false) == -1);
    CHECK(!a.armed);
}

static void restore(void)
{
    CHECK(psu_restore_on(true, false));
    CHECK(!psu_restore_on(true, true));
    CHECK(!psu_restore_on(false, false));
    CHECK(!psu_restore_on(false, true));
}

int main(void)
{
    shutdown_turns_off_after_delay();
    never_seen_host_stays_on();
    pulled_cable_stays_on();
    link_drop_restarts_count();
    reboot_stays_on();
    wake_request_cancels();
    supply_off_does_nothing();
    restore();
    printf("%d failed\n", s_fail);
    return s_fail != 0;
}
