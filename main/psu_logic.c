#include "psu_logic.h"

void psu_auto_reset(psu_auto_t *a)
{
    a->armed = false;
    a->quiet_since_ms = -1;
}

bool psu_auto_step(psu_auto_t *a, int64_t now_ms, bool supply_on, bool link_up, bool host_up,
                   int64_t delay_ms)
{
    if (!supply_on) {
        psu_auto_reset(a);
        return false;
    }
    if (host_up) {
        a->armed = true;
        a->quiet_since_ms = -1;
        return false;
    }
    if (!a->armed || !link_up) {
        a->quiet_since_ms = -1;
        return false;
    }
    if (a->quiet_since_ms < 0) {
        a->quiet_since_ms = now_ms;
    }
    return now_ms - a->quiet_since_ms >= delay_ms;
}

bool psu_auto_pending(const psu_auto_t *a)
{
    return a->quiet_since_ms >= 0;
}

bool psu_restore_on(bool saved_on, bool lost_power)
{
    return saved_on && !lost_power;
}
