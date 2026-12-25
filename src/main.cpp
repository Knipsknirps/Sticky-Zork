#include "hardware_test.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/soc.h"

extern "C" void app_main()
{
    constexpr char tag[] = "sticky_zork";
    ESP_LOGI(tag, "Hardware diagnostic starting");

    // Espressif QEMU exposes this signature in the emulated APB control block.
    constexpr uintptr_t qemu_signature_register = DR_REG_APB_CTRL_BASE + 0x3f8;
    if (REG_READ(qemu_signature_register) == 0x51454d55) {
        ESP_LOGI(tag, "QEMU detected: physical display, touch and SD are not simulated");
        ESP_LOGI(tag, "Simulator smoke test ready");
    } else {
        run_hardware_test();
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
