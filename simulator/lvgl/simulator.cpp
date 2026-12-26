#include <cstdint>
#include <cstring>

#include "keyboard_ui.h"

namespace {
constexpr int width = 800;
constexpr int height = 480;
uint16_t pixels[width * height];
uint8_t rgb[width * height * 3];
lv_point_t pointer;
bool pressed;
unsigned ready_events;
unsigned layout_choice;
KeyboardUi *ui;

void command_ready(lv_event_t *)
{
    ++ready_events;
}

void layout_clicked(lv_event_t *event)
{
    layout_choice = lv_event_get_current_target_obj(event) == ui->layout_de ? 1 : 2;
}

void flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    for (int i = 0; i < width * height; ++i) {
        const unsigned color = pixels[i];
        const unsigned r = (color >> 11) & 31;
        const unsigned g = (color >> 5) & 63;
        const unsigned b = color & 31;
        const uint8_t v = r * 299U * 63U + g * 587U * 31U + b * 114U * 63U
                          >= 500U * 31U * 63U ? 255 : 0;
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = v;
    }
    lv_display_flush_ready(display);
}

void read_pointer(lv_indev_t *, lv_indev_data_t *data)
{
    data->point = pointer;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
}

extern "C" {
int sim_init()
{
    lv_init();
    lv_display_t *display = lv_display_create(width, height);
    if (!display) return 0;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *input = lv_indev_create();
    if (!input) return 0;
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, read_pointer);
    ui = create_keyboard_ui();
    lv_obj_add_event_cb(ui->input, command_ready, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(ui->layout_de, layout_clicked, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(ui->layout_us, layout_clicked, LV_EVENT_CLICKED, nullptr);
    return 1;
}

void sim_step(unsigned ms)
{
    lv_tick_inc(ms);
    lv_timer_handler();
}

void sim_pointer(int x, int y, int down)
{
    pointer.x = x;
    pointer.y = y;
    pressed = down != 0;
}

const uint8_t *sim_frame() { return rgb; }
unsigned sim_layout_choice() { return layout_choice; }
void sim_show_layout()
{
    lv_obj_remove_flag(ui->layout_status, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(ui->layout_de, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(ui->layout_us, LV_OBJ_FLAG_HIDDEN);
}
const char *sim_text() { return lv_textarea_get_text(ui->input); }
void sim_add_codepoint(uint32_t c) { keyboard_ui_insert_codepoint(ui->input, c); }
int sim_input_has_glyph(uint32_t codepoint)
{
    lv_font_glyph_dsc_t glyph = {};
    const lv_font_t *font = lv_obj_get_style_text_font(ui->input, LV_PART_MAIN);
    return lv_font_get_glyph_dsc(font, &glyph, codepoint, 0) && !glyph.is_placeholder;
}
const char *sim_bluetooth_status() { return lv_label_get_text(ui->bluetooth_status); }
int sim_hidden() { return lv_obj_has_flag(ui->keyboard, LV_OBJ_FLAG_HIDDEN); }
int sim_mode() { return lv_keyboard_get_mode(ui->keyboard); }
unsigned sim_ready_events() { return ready_events; }
int sim_confirm_hidden()
{
    const char * const *map = lv_keyboard_get_map_array(ui->keyboard);
    uint32_t count = 0;
    for (uint32_t i = 0; map[i][0] != '\0'; ++i) {
        if (std::strcmp(map[i], "\n") != 0) ++count;
    }
    return count > 0 && lv_buttonmatrix_has_button_ctrl(
                            ui->keyboard, count - 1, LV_BUTTONMATRIX_CTRL_HIDDEN);
}

void sim_rect(int object, int *out)
{
    lv_obj_t *obj = object == 0 ? ui->keyboard :
                    object == 1 ? ui->toggle :
                    object == 2 ? ui->toggle_label :
                    object == 3 ? ui->bluetooth_scan : ui->bluetooth_status;
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    out[0] = area.x1;
    out[1] = area.y1;
    out[2] = area.x2;
    out[3] = area.y2;
}
}
