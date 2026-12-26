#include "hardware_test.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/soc.h"

#ifdef STICKY_TOUCH_GAME
#include "esp_heap_caps.h"
#include "esp_private/startup_internal.h"
#include "esp_rom_sys.h"

#ifdef STICKY_QEMU_HEAP_TEST
#include "esp_private/esp_psram_extram.h"
#endif

extern "C" void sticky_early_heap_check(const char *stage)
{
    const bool internal = heap_caps_check_integrity(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT, true);
    esp_rom_printf("sticky_heap early %s: internal=%s\n", stage, internal ? "OK" : "FAIL");
}

ESP_SYSTEM_INIT_FN(sticky_heap_after_heap_init, CORE, BIT(0), 101)
{
    sticky_early_heap_check("after heap init");
    return ESP_OK;
}

ESP_SYSTEM_INIT_FN(sticky_heap_after_psram_init, CORE, BIT(0), 104)
{
    sticky_early_heap_check("after PSRAM heap registration");
    return ESP_OK;
}

ESP_SYSTEM_INIT_FN(sticky_heap_before_constructors, CORE, BIT(0), 999)
{
    sticky_early_heap_check("before constructors");
    return ESP_OK;
}

ESP_SYSTEM_INIT_FN(sticky_heap_after_constructors, SECONDARY, BIT(0), 000)
{
    sticky_early_heap_check("after constructors");
    return ESP_OK;
}

ESP_SYSTEM_INIT_FN(sticky_heap_after_secondary_init, SECONDARY, BIT(0), 999)
{
    sticky_early_heap_check("after secondary init");
    return ESP_OK;
}
#endif

#ifdef STICKY_SERIAL_INTERPRETER
int bocfel_main(int argc, char **argv);
#endif

extern "C" void app_main()
{
#ifdef STICKY_TOUCH_GAME
    sticky_early_heap_check("app_main entry");
#endif
    constexpr char tag[] = "sticky_zork";
    ESP_LOGI(tag, "Hardware diagnostic starting");

    // Espressif QEMU exposes this signature in the emulated APB control block.
    constexpr uintptr_t qemu_signature_register = DR_REG_APB_CTRL_BASE + 0x3f8;
    if (REG_READ(qemu_signature_register) == 0x51454d55) {
        ESP_LOGI(tag, "QEMU detected: physical display, touch and SD are not simulated");
#ifdef STICKY_QEMU_HEAP_TEST
        if (esp_psram_extram_reserve_dma_pool(8192) != ESP_OK) {
            ESP_LOGE(tag, "QEMU DMA pool reservation failed");
            return;
        }
        sticky_early_heap_check("after QEMU DMA pool");
#endif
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
