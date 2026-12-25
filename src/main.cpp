#include "hardware_test.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/soc.h"

#ifdef STICKY_SERIAL_INTERPRETER
int bocfel_main(int argc, char **argv);
#endif

extern "C" void app_main()
{
    constexpr char tag[] = "sticky_zork";
    ESP_LOGI(tag, "Hardware diagnostic starting");

    // Espressif QEMU exposes this signature in the emulated APB control block.
    constexpr uintptr_t qemu_signature_register = DR_REG_APB_CTRL_BASE + 0x3f8;
    if (REG_READ(qemu_signature_register) == 0x51454d55) {
        ESP_LOGI(tag, "QEMU detected: physical display, touch and SD are not simulated");
#ifdef STICKY_SERIAL_INTERPRETER
        char program[] = "bocfel";
        char version[] = "-v";
        char *arguments[] = {program, version, nullptr};
        const int result = bocfel_main(2, arguments);
        if (result != 0) {
            ESP_LOGE(tag, "Bocfel self-test failed: %d", result);
            return;
        }
        ESP_LOGI(tag, "Bocfel interpreter self-test passed");
#endif
        ESP_LOGI(tag, "Simulator smoke test ready");
    } else {
        run_hardware_test();
    }

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
