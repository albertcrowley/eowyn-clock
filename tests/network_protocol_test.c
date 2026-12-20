#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../components/clock_network/network_protocol.h"

int clock_dns_reply(const uint8_t *query, unsigned size, uint8_t *reply, unsigned capacity);

int main(void)
{
    clock_wifi_credentials_t credentials = {0};
    assert(!clock_credentials_valid(&credentials));
    strcpy(credentials.ssid, "Example network");
    assert(clock_credentials_valid(&credentials));
    strcpy(credentials.password, "short");
    assert(!clock_credentials_valid(&credentials));
    strcpy(credentials.password, "example-password");
    assert(clock_credentials_valid(&credentials));
    memset(credentials.ssid, 's', sizeof(credentials.ssid));
    assert(!clock_credentials_valid(&credentials));
    credentials.ssid[32] = 0;
    assert(clock_credentials_valid(&credentials));
    memset(credentials.password, 'a', 64);
    credentials.password[64] = 0;
    assert(clock_credentials_valid(&credentials));
    credentials.password[63] = 'x';
    assert(!clock_credentials_valid(&credentials));
    memset(credentials.password, 'p', sizeof(credentials.password));
    assert(!clock_credentials_valid(&credentials));
    clock_secret_clear(&credentials, sizeof(credentials));
    for (unsigned i = 0; i < sizeof(credentials); ++i) assert(((uint8_t *)&credentials)[i] == 0);
    uint8_t query[512] = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0,
                         3, 'w', 'w', 'w', 0, 0, 1, 0, 1};
    uint8_t response[514];
    memset(response, 0x5a, sizeof(response));
    assert(clock_dns_reply(query, 21, response + 1, 512) == 37);
    assert(response[0] == 0x5a && response[513] == 0x5a);
    assert(response[1] == 0x12 && response[2] == 0x34 && response[3] == 0x85);
    assert(response[34] == 192 && response[35] == 168 && response[36] == 4 && response[37] == 1);
    assert(clock_dns_reply(query, 21, response, 36) == 0);
    for (unsigned i = 0; i < 21; ++i) assert(clock_dns_reply(query, i, response, 512) == 0);
    query[18] = 28;
    assert(clock_dns_reply(query, 21, response, 512) == 21);
    assert(response[7] == 0);
    query[12] = 0xc0;
    assert(clock_dns_reply(query, 21, response, 512) == 0);
    uint32_t random = 1;
    for (unsigned test = 0; test < 10000; ++test) {
        for (unsigned i = 0; i < sizeof(query); ++i) {
            random = random * 1664525 + 1013904223;
            query[i] = random >> 24;
        }
        memset(response, 0x5a, sizeof(response));
        int result = clock_dns_reply(query, random % 513, response + 1, 512);
        assert(result >= 0 && result <= 512 && response[0] == 0x5a && response[513] == 0x5a);
    }
    return 0;
}
