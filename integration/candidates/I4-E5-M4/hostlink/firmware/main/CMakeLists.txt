idf_component_register(
    SRCS main.c usb_ncm.c wifi_ap.c http.c vehicle.c can_hw.c eth_bridge.c kline.c tcp_ports.c
         ../../core/sha256.c ../../core/vl_core.c ../../core/vl_policy.c ../../core/vl_isotp.c ../../core/vl_uds.c
         ../../core/vl_profile.c ../../core/vl_bridge.c ../../core/vl_session.c ../../core/vl_diag.c ../../core/vl_elm.c
         ../../core/vl_slcan.c ../../core/vl_vehicle.c
    INCLUDE_DIRS "." "../../core"
    EMBED_TXTFILES ../../ui/index.html
    PRIV_REQUIRES esp_driver_gpio esp_adc esp_timer esp_netif esp_event esp_wifi esp_http_server nvs_flash
                  bootloader_support esp_hw_support lwip esp_driver_twai esp_eth esp_driver_uart esp_rom)
target_compile_definitions(${COMPONENT_LIB} PRIVATE VL_BUILD_ID="$ENV{VCI_BUILD_ID}")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
