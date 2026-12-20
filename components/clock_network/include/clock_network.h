#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool ready;
    bool connected;
    bool provisioning;
    bool secure_storage;
    bool time_valid;
    uint32_t time_generation;
    int64_t utc_seconds;
    int64_t sampled_at_us;
    char message[128];
    char ip[16];
    char setup_ssid[33];
    char setup_password[17];
} clock_network_status_t;

void clock_network_start(void);
void clock_network_get_status(clock_network_status_t *status);
bool clock_network_configure(void);
bool clock_network_reset(void);
bool clock_network_stop_setup(void);
