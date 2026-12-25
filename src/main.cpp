#include "adventure_ui.h"
#include "story_catalog.h"

#include "esp_log.h"

namespace {

constexpr char kTag[] = "sticky_zork";

}  // namespace

extern "C" void app_main()
{
    AdventureUiModel ui;
    if (!ui.append_text("Sticky-Zork core ready.\nSelect a Zork story to begin.", 40)) {
        ESP_LOGE(kTag, "Failed to initialize text transcript");
        return;
    }

    ESP_LOGI(kTag, "Adventure UI model initialized with %u transcript lines",
             static_cast<unsigned>(ui.history_line_count()));
    for (const StoryDescriptor &story : story_catalog()) {
        ESP_LOGI(kTag, "Available story: %.*s (%.*s)",
                 static_cast<int>(story.title.size()), story.title.data(),
                 static_cast<int>(story.file_name.size()), story.file_name.data());
    }
}
