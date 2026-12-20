idf_component_register(
    SRCS "network.c" "portal.c" "credential_store.c" "dns_server.c" "network_protocol.c" "network_smoke_test.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    PRIV_REQUIRES esp_wifi esp_netif esp_event esp_http_server esp_timer nvs_flash
                  nvs_sec_provider efuse json esp_hosted esp_wifi_remote esp_http_client bootloader_support
    EMBED_TXTFILES "portal.html")
if(CLOCK_NETWORK_SELF_TEST)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CLOCK_NETWORK_SELF_TEST=1)
endif()
