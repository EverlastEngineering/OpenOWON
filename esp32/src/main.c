/* OpenOWON Link: the ESP32-C3 inside the meter (docs/link.md).
 *
 * Order matters at power-up: the reset wire is released first (it must
 * never hold the meter in reset), then the health record (a failed
 * allocation is caught from here on), storage, the meter link, Wi-Fi and
 * the web server; the health check once they are all up. */
#include "board.h"
#include "esp_log.h"
#include "link.h"

void app_main(void)
{
    link_set_reset_pin();
    health_start();
    ESP_LOGI("main", "OpenOWON Link %s", LINK_FW_VERSION);
    store_init();
    ntp_start();
    release_start();
    link_start();
    wifi_start();
    web_start();
    tcp_start();
    link_alloc_backlog();
    health_run();
}
