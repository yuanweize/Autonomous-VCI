// I4-E5 r18 pins used by the hostlink-0.4.0 image. Checked against DFM/nets.xml (E5 netlist) by hostlink/tests/pins_check.py.
#pragma once
#ifndef PCB_SHA
#define PCB_SHA "E5-PCB-SHA-NOT-SET"   // set by build.sh from the frozen E5 board
#endif
#define BOARD_REV "I4-E5r18"
// Vehicle-side control. Every line has a hardware default that is the safe state (pull resistor in brackets), so a
// reset, a hang with the pin released, or deep sleep all leave the vehicle side isolated:
#define PIN_INHIBIT 46     // high (R18 4k7 up): both CAN TXD forced recessive (U4), K TX blocked (U9), U10 watchdog disabled (SET0)
#define PIN_K_BLOCK 49     // high (R26 4k7 up): K-Line TX blocked via U9
#define PIN_STB_A 6        // high (R10 10k up): TCAN1044A standby (wake-up pattern on RXD)
#define PIN_STB_B 7        // high (R14 10k up)
#define PIN_PHY_RESET_N 14 // low (R49 10k down): LAN8742A held in reset
#define PIN_WD_KICK 1      // low (R111 100k down): U10 WDI, falling edge = kick
#define PIN_ACT_EN 40      // low (R133 100k down at Q31 base): DLC pin 8 activation off
// CAN (S31 on-chip CAN FD controllers 0/1 via U4 gate to TCAN1044A U2/U3)
#define PIN_TWAI0_TX 2
#define PIN_TWAI0_RX 3     // LP_GPIO3: deep-sleep EXT1 wake source (TCAN standby RXD low on wake-up pattern)
#define PIN_TWAI1_TX 4
#define PIN_TWAI1_RX 5     // LP_GPIO5
// K-Line (L9637 U5 through U9)
#define PIN_K_TX 38
#define PIN_K_RX 39
// Vehicle Ethernet: LAN8742A RMII, PHY address 0 (RXER/PHYAD0 pulled down), 50 MHz REFCLKO -> GPIO13 (INTSEL pulled down)
#define PIN_RMII_TXD0 8
#define PIN_RMII_TXD1 9
#define PIN_MDC 10
#define PIN_MDIO 11
#define PIN_RMII_TX_EN 12
#define PIN_RMII_CLK 13
#define PIN_RMII_CRS_DV 15
#define PIN_RMII_RXD1 18
#define PIN_RMII_RXD0 19
#define ETH_PHY_ADDR 0
// E5 power / host sense (digital, no cross-barrier analogue):
#define PIN_V1OK 47        // U13 ISOUSB211 V1OK: high = host-side VBUS present
#define PIN_PWR_ST 16      // U12 TPS2121 ST via R121 10k pull-up: high = CAR5 (vehicle) powers the board
// Sense (ADC1 single-ended, 12 dB; IDF channel k = GPIO42+k, soc/esp32s31/include/soc/adc_channel.h).
#define ADC_CH_PROT 1      // GPIO43 VIN_ADC
#define ADC_CH_ID 0        // GPIO42 ID_ADC (adapter ID resistor, core/vl_profile.h)
#define ADC_CH_ACT 3       // GPIO45 ACT_ADC: DLC pin 8 readback through R135/R136 100k/10k
#define DIV_ACT_NUM 11     // pin8 = ACT_ADC * (100k+10k)/10k
#define PIN_LED 44         // LED net -> R92 -> D12 -> GND (active high inferred from footprint, not bench-checked)
#define DIV_PROT_NUM 16    // PROT = pin * (150k+10k)/10k
#define DIV_PROT_DEN 1
// hostlink-0.4.0: activation is possible, but only when the session supervisor requests it (ENET session, explicit
// pin-8 profile, unit at acceptance level 2) and the vl_act interlock agrees. See core/vl_session.h, core/vl_policy.h.
#define VL_IMAGE_ALLOWS_ACTIVATION 1
