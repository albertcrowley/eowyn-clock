#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "network_protocol.h"

bool clock_credentials_valid(const clock_wifi_credentials_t *credentials)
{
    size_t ssid = strnlen(credentials->ssid, sizeof(credentials->ssid));
    size_t password = strnlen(credentials->password, sizeof(credentials->password));
    if (!ssid || ssid > 32 || password > 64 || (password && password < 8)) return false;
    if (password == 64) {
        for (unsigned i = 0; i < 64; ++i) {
            char c = credentials->password[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
        }
    }
    return true;
}

// Kept independent of ESP-IDF for malformed packet regression tests.
void clock_secret_clear(void *data, unsigned size)
{
    volatile uint8_t *bytes = data;
    while (size--) *bytes++ = 0;
}

int clock_dns_reply(const uint8_t *query, unsigned size, uint8_t *reply, unsigned capacity)
{
    if (size < 17 || size > capacity || query[2] & 0xf8 ||
        query[4] != 0 || query[5] != 1 || query[6] || query[7] || query[8] || query[9]) return 0;
    unsigned position = 12;
    while (position < size && query[position]) {
        unsigned length = query[position++];
        if (length > 63 || position + length >= size) return 0;
        position += length;
    }
    if (position >= size || position + 5 > size) return 0;
    unsigned end = position + 5;
    bool answer = query[position + 1] == 0 && query[position + 2] == 1 &&
                  query[position + 3] == 0 && query[position + 4] == 1;
    if (end + (answer ? 16 : 0) > capacity) return 0;
    memcpy(reply, query, end);
    reply[2] = 0x84 | (query[2] & 1);
    reply[3] = query[3] & 0x10;
    memset(reply + 6, 0, 6);
    if (answer) {
        static const uint8_t record[] = {0xc0, 0x0c, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
        memcpy(reply + end, record, sizeof(record));
        reply[7] = 1;
        end += sizeof(record);
    }
    return (int)end;
}
