#ifndef E2_SHA
#define E2_SHA "E5-PCB-SHA-NOT-SET"  /* name kept for E2 sources; value is the I4-E5 PCB SHA-256, set at build */
#endif
#define BOARD_REV "I4-E5r15"
/* E5 sense pins (fixes F-ADC for this image): ADC1 single-ended ch k = GPIO42+k */
#define PROBE_ADC_PROT 1   /* GPIO43 VIN_ADC */
#define PROBE_ADC_ID 0     /* GPIO42 ID_ADC */
#define PROBE_PIN_V1OK 47  /* U13 V1OK, digital */
#define PROBE_PIN_PWR_ST 16 /* U12 ST, digital */
#define PROBE_PIN_ACT_EN 40 /* r15 ACT_EN: held low (DLC pin 8 not driven) */
#define PROBE_ADC_ACT 3    /* GPIO45 ACT_ADC: DLC pin 8 / 11 */
