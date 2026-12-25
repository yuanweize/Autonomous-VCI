// Compile/link test ONLY. The driver references below must survive garbage collection.
// Never initialize a radio, PHY, USB peripheral or CAN transmitter from this unit.
#include "esp_eth_mac_esp.h"
#include "esp_eth_phy.h"
#include "esp_wifi.h"
#include "hal/usb_dwc_hal.h"
#include "hal/usb_utmi_hal.h"
const eth_esp32_emac_config_t fixture_rmii={
    .smi_gpio={.mdc_num=10,.mdio_num=11},
    .interface=EMAC_DATA_INTERFACE_RMII,
    .clock_config.rmii={.clock_mode=EMAC_CLK_EXT_IN,.clock_gpio=13},
    .clock_config_out_in.rmii={.clock_mode=EMAC_CLK_EXT_IN,.clock_gpio=-1},
    .dma_burst_len=ETH_DMA_BURST_LEN_16,
    .emac_dataif_gpio.rmii={.tx_en_num=12,.txd0_num=8,.txd1_num=9,
        .crs_dv_num=15,.rxd0_num=19,.rxd1_num=18}
};
const void *const fixture_symbols[]={
    &fixture_rmii, esp_eth_mac_new_esp32, esp_eth_phy_new_generic,
    esp_wifi_init, esp_wifi_start, usb_dwc_hal_init, usb_utmi_hal_enable_data_pulldowns
};
