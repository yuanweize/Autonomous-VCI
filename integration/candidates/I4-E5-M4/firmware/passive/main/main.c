// I4-E5 isolated self-test. Drivers remain inhibited. Never releases STB, INHIBIT or K_BLOCK.
// Console: USB Serial/JTAG on TP8/TP9 (IO33/IO34) or UART0 TP3/TP4. J1 is the HS OTG PHY; no
// device stack is built here, so J1 does not enumerate with this image.
#include "driver/gpio.h"
#include "bench.h"
#include "loop.h"
#include <unistd.h>
#include "esp_adc/adc_oneshot.h"
#include "board_id.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "capture.h"
#if !CONFIG_IDF_TARGET_ESP32S31 || CONFIG_TWAI_ISR_CACHE_SAFE
#error Target S31 only. Do not promise IRAM safety until the entire callback path is audited.
#endif
static Capture cap;
typedef struct { twai_node_handle_t node; unsigned index; atomic_uint reject,skipped; } Link;
static Link links[2];
static bool receive(twai_node_handle_t n,const twai_rx_done_event_data_t *evt,void *arg){
    Link *l=arg;
    Frame f={.channel=l->index,.us=esp_timer_get_time()};
    twai_frame_t r={.buffer=f.data,.buffer_len=sizeof f.data};
    if(twai_node_receive_from_isr(n,&r)!=ESP_OK || r.header.rtr || r.header.dlc>15 ||
       (!r.header.fdf && (r.header.dlc>8 || r.header.brs))){
        atomic_fetch_add(&l->reject,1);
        return false;
    }
    f.id=r.header.id;
    f.flags=(r.header.ide?EXT:0)|(r.header.fdf?FD:0)|(r.header.brs?BRS:0);
    f.len=twaifd_dlc2len(r.header.dlc);
    if(!atomic_load(&cap.active))atomic_fetch_add(&l->skipped,1);
    else publish(&cap,&f);
    return false;
}
void app_main(void){
    // 46 INHIBIT, 49 K_BLOCK, 6/7 STB high; 14 PHY_RESET_N low; 1 WD_KICK low (U10 disabled while INHIBIT high);
    // r15: 40 ACT_EN low (DLC pin 8 activation never driven by this image)
    const int pin[]={46,49,6,7,14,1,PROBE_PIN_ACT_EN};
    for(unsigned i=0;i<7;i++){
        ESP_ERROR_CHECK(gpio_set_level(pin[i],pin[i]!=14&&pin[i]!=1&&pin[i]!=PROBE_PIN_ACT_EN));
        ESP_ERROR_CHECK(gpio_set_direction(pin[i],GPIO_MODE_OUTPUT));
    }
    ESP_LOGI("E4","HOLD %s board=%s",BOARD_REV,E2_SHA);
    ESP_ERROR_CHECK(e2_test());
    adc_oneshot_unit_handle_t adc;
    const adc_oneshot_unit_init_cfg_t unit={.unit_id=ADC_UNIT_1};
    const adc_oneshot_chan_cfg_t raw={.bitwidth=ADC_BITWIDTH_DEFAULT,.atten=ADC_ATTEN_DB_12};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit,&adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc,(adc_channel_t)PROBE_ADC_PROT,&raw));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc,(adc_channel_t)PROBE_ADC_ID,&raw));
    ESP_ERROR_CHECK(gpio_set_direction(PROBE_PIN_V1OK,GPIO_MODE_INPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PROBE_PIN_PWR_ST,GPIO_MODE_INPUT));
    reset_stopped(&cap);
    const twai_event_callbacks_t cb={.on_rx_done=receive};
    for(unsigned i=0;i<2;i++){
        Link *l=&links[i]; l->index=i;
        const twai_onchip_node_config_t cfg={
            .io_cfg={.tx=-1,.rx=i?GPIO_NUM_5:GPIO_NUM_3,.quanta_clk_out=-1,.bus_off_indicator=-1},
            .bit_timing.bitrate=500000,.data_timing.bitrate=2000000,
            .flags={.enable_listen_only=true,.no_receive_rtr=true}
        };
        ESP_ERROR_CHECK(twai_new_node_onchip(&cfg,&l->node));
        ESP_ERROR_CHECK(twai_node_register_event_callbacks(l->node,&cb,l));
    }
    for(unsigned i=0;i<2;i++) ESP_ERROR_CHECK(twai_node_enable(links[i].node));
    atomic_store(&cap.active,true);
    unsigned long count[2]={0};
    int64_t last=esp_timer_get_time(),next=last+1000000;
    int64_t worst=0,age[2]={0};
    for(;;){
        int64_t now=esp_timer_get_time();
        if(now-last>worst)worst=now-last;
        last=now;
        Frame frame;
        for(unsigned j=0;j<CAP;j++){
            for(unsigned i=0;i<2;i++) if(consume(&cap,i,&frame)){
                count[i]++;
                int64_t delay=esp_timer_get_time()-(int64_t)frame.us;
                if(delay>age[i])age[i]=delay;
            }
        }
        if(esp_timer_get_time()>=next){
            for(unsigned i=0;i<2;i++){
                ESP_LOGI("bench","ch=%u drained=%lu peak=%u queue_drop=%u rejected=%u inactive=%u max_poll_us=%lld max_age_us=%lld",
                    i,count[i],atomic_load(&cap.bus[i].peak),
                    atomic_load(&cap.bus[i].drops),atomic_load(&links[i].reject),
                    atomic_load(&links[i].skipped),(long long)worst,(long long)age[i]);
            }
            int sense[2]={-1,-1};
            if(adc_oneshot_read(adc,(adc_channel_t)PROBE_ADC_PROT,&sense[0])!=ESP_OK) sense[0]=-1;
            if(adc_oneshot_read(adc,(adc_channel_t)PROBE_ADC_ID,&sense[1])!=ESP_OK) sense[1]=-1;
            ESP_LOGI("E5","INHIBIT asserted. raw PROT(ch%d)=%d ID(ch%d)=%d V1OK=%d PWR_ST=%d",PROBE_ADC_PROT,sense[0],PROBE_ADC_ID,sense[1],gpio_get_level(PROBE_PIN_V1OK),gpio_get_level(PROBE_PIN_PWR_ST));
            next=esp_timer_get_time()+1000000;
        }
        // Default USB Serial/JTAG simple VFS (TP8/TP9) is non-blocking. Never changes STB.
        uint8_t rx[64];
        int nr=read(STDIN_FILENO,rx,sizeof rx);
        for(int i=0;i<nr;i++)e2_console_byte(rx[i]);
        vTaskDelay(1);
    }
}
