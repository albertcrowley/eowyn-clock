#include "clock_network.h"

static clock_network_status_t status = {
    .message = "Desktop simulator: Wi-Fi provisioning runs on the panel. Manual time works offline.",
};

void clock_network_start(void) {}
void clock_network_get_status(clock_network_status_t *destination) { *destination = status; }
bool clock_network_configure(void) { return false; }
bool clock_network_reset(void) { return false; }
bool clock_network_stop_setup(void) { return false; }

void clock_network_simulate_utc(int64_t utc_seconds, int64_t sampled_at_us)
{
    status.time_valid = true;
    status.utc_seconds = utc_seconds;
    status.sampled_at_us = sampled_at_us;
    ++status.time_generation;
}
