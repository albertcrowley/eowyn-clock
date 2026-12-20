#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char ssid[33];
    char password[65];
} clock_wifi_credentials_t;

bool clock_credentials_valid(const clock_wifi_credentials_t *credentials);
void clock_secret_clear(void *data, unsigned size);
int clock_dns_reply(const uint8_t *query, unsigned size, uint8_t *reply, unsigned capacity);
