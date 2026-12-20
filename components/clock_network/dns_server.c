/* Captive DNS follows the ESP-IDF 5.4.2 captive_portal example (CC0-1.0).
 * Parsing is bounded; the socket is confined to the setup AP address. */
#include "network_internal.h"

#include <errno.h>
#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static TaskHandle_t task;
static atomic_bool running;
static atomic_bool finished = true;

static void serve(void *argument)
{
    (void)argument;
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons(53),
        .sin_addr.s_addr = inet_addr("192.168.4.1")};
    struct timeval timeout = {.tv_usec = 250000};
    if (sock >= 0 && bind(sock, (struct sockaddr *)&address, sizeof(address)) == 0 &&
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0) {
        while (atomic_load(&running)) {
            uint8_t query[512], reply[512];
            struct sockaddr_in peer;
            socklen_t length = sizeof(peer);
            int size = recvfrom(sock, query, sizeof(query), 0, (struct sockaddr *)&peer, &length);
            if (size > 0) {
                int result = clock_dns_reply(query, size, reply, sizeof(reply));
                if (result > 0) sendto(sock, reply, result, 0, (struct sockaddr *)&peer, length);
            } else if (size < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                break;
            }
        }
    }
    if (sock >= 0) close(sock);
    atomic_store(&running, false);
    atomic_store(&finished, true);
    vTaskDelete(NULL);
}

esp_err_t clock_dns_start(void)
{
    if (task) return ESP_ERR_INVALID_STATE;
    atomic_store(&running, true);
    atomic_store(&finished, false);
    if (xTaskCreate(serve, "clock_dns", 4096, NULL, 3, &task) != pdPASS) {
        task = NULL;
        atomic_store(&running, false);
        atomic_store(&finished, true);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void clock_dns_stop(void)
{
    atomic_store(&running, false);
    while (!atomic_load(&finished)) vTaskDelay(pdMS_TO_TICKS(10));
    task = NULL;
}
