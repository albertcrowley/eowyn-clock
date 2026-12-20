#pragma once

#include "clock_network.h"
#include "esp_err.h"
#include "esp_wifi.h"
#include "network_protocol.h"

void clock_network_random(void *data, unsigned size);

bool clock_network_connect(const clock_wifi_credentials_t *credentials);
bool clock_network_scan(void);
unsigned clock_network_scan_results(wifi_ap_record_t *records, unsigned capacity);
esp_err_t clock_store_init(void);
esp_err_t clock_store_load(clock_wifi_credentials_t *credentials);
esp_err_t clock_store_save(const clock_wifi_credentials_t *credentials);
esp_err_t clock_store_reset(void);
esp_err_t clock_portal_start(void);
void clock_portal_stop(void);
esp_err_t clock_dns_start(void);
void clock_dns_stop(void);
