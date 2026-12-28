#include "game_storage.h"
#include "game_ui.h"
#include "sticky_bridge.h"
#include "zterp.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

int bocfel_main(int argc, char **argv);

namespace {
constexpr int width = 800, height = 480;
uint16_t pixels[width * height];
uint8_t rgb[width * height * 3];
lv_point_t pointer;
bool pressed;
GameUi *ui;
StoryScan stories;
std::string directory, story_path;
std::unique_ptr<GameStorage> storage;
std::thread interpreter;
std::mutex mutex;
std::condition_variable changed;
enum class Type { Output, Input, Save, Restore, SaveResult, Finished };
struct Event { Type type; std::string text; };
struct Reply { unsigned choice; std::string text; };
std::deque<Event> events;
std::deque<Reply> replies;
std::string output, input;
std::size_t input_offset;
std::atomic<bool> stopping{false};
int phase; // 0 picker, 1 running, 2 command, 3 save, 4 restore, 5 finished
std::atomic<unsigned> yield_count{0};

void post(Type type, const std::string &text = {})
{
    std::unique_lock<std::mutex> lock(mutex);
    changed.wait(lock, [] { return stopping || events.size() < 12; });
    if (!stopping) events.push_back({type, text});
}

bool receive(Reply &reply)
{
    std::unique_lock<std::mutex> lock(mutex);
    changed.wait(lock, [] { return stopping || !replies.empty(); });
    if (stopping) return false;
    reply = replies.front();
    replies.pop_front();
    return true;
}

bool send(Reply reply)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (replies.size() >= 2 || stopping) return false;
    replies.push_back(reply);
    changed.notify_all();
    return true;
}

bool start(void *, unsigned index)
{
    if (index >= stories.names.size()) return false;
    story_path = directory + "/" + stories.names[index];
    storage.reset(new GameStorage(story_path));
    phase = 1;
    interpreter = std::thread([] {
        char program[] = "bocfel", no_config[] = "-C", undo_limit[] = "-u4";
        char *args[] = {program, no_config, undo_limit, &story_path[0], nullptr};
        const int result = bocfel_main(4, args);
        sticky_bocfel::flush();
        post(Type::Finished, result ? "\n[Interpreter failed]\n" : "\n[Interpreter finished]\n");
    });
    return true;
}
bool submit(void *, const char *text)
{
    if (!send({0, text})) return false;
    phase = 1;
    return true;
}
bool slot(void *, unsigned choice)
{
    if (!send({choice, {}})) return false;
    phase = 1;
    return true;
}

SlotState slot_state(void *, unsigned choice)
{
    return storage ? storage->slot_state(choice) : SlotState::Error;
}

void flush_display(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    for (int i = 0; i < width * height; ++i) {
        const unsigned color = pixels[i];
        const unsigned r = (color >> 11) & 31;
        const unsigned g = (color >> 5) & 63;
        const unsigned b = color & 31;
        const uint8_t value = r * 299U * 63U + g * 587U * 31U + b * 114U * 63U
                              >= 500U * 31U * 63U ? 255 : 0;
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = value;
    }
    lv_display_flush_ready(display);
}
void read_pointer(lv_indev_t *, lv_indev_data_t *data)
{
    data->point = pointer;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
}

namespace sticky_bocfel {
void yield()
{
    ++yield_count;
    if (stopping.load()) zquit();
    std::this_thread::yield();
}

std::size_t write(const void *buffer, std::size_t length)
{
    const char *bytes = static_cast<const char *>(buffer);
    for (std::size_t i = 0; i < length; ++i) {
        output.push_back(bytes[i]);
        if (output.size() == 191 || bytes[i] == '\n') flush();
    }
    return length;
}
void flush()
{
    if (!output.empty()) {
        post(Type::Output, output);
        output.clear();
    }
}
std::size_t read(void *buffer, std::size_t length)
{
    if (input_offset == input.size()) {
        flush();
        post(Type::Input);
        Reply reply;
        if (!receive(reply)) return 0;
        input = reply.text + '\n';
        input_offset = 0;
    }
    const auto count = std::min(length, input.size() - input_offset);
    std::memcpy(buffer, input.data() + input_offset, count);
    input_offset += count;
    return count;
}
bool choose_file(FilePurpose purpose, FileMode mode, std::string &path)
{
    if (purpose != FilePurpose::Save || (mode != FileMode::Write && mode != FileMode::Read)) return false;
    flush();
    post(mode == FileMode::Write ? Type::Save : Type::Restore);
    Reply reply;
    if (!receive(reply) || !reply.choice) return false;
    std::string error;
    const bool ok = mode == FileMode::Write ? storage->prepare_save(reply.choice & 0xffU, path, error,
                                                                   (reply.choice & 0x100U) != 0)
                                            : storage->restore_path(reply.choice, path, error);
    if (!ok || !error.empty()) post(Type::Output, "\n[" + error + "]\n");
    return ok;
}
bool finish_save(bool success)
{
    std::string error;
    const bool ok = storage->finish_save(success, error);
    post(Type::SaveResult, ok && error.empty() ? "1" : "0");
    if (!ok || !error.empty()) post(Type::Output, "\n[" + error + "]\n");
    return ok;
}
}

extern "C" {
int sim_game_init(const char *dir)
{
    directory = dir;
    stories = scan_stories(directory);
    lv_init();
    lv_display_t *display = lv_display_create(width, height);
    if (!display) return 0;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush_display);
    lv_indev_t *indev = lv_indev_create();
    if (!indev) return 0;
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, read_pointer);
    ui = game_ui_create(stories, {start, submit, slot, nullptr, slot_state}, nullptr);
    return 1;
}

void sim_game_step(unsigned ms)
{
    for (unsigned i = 0; i < 12; ++i) {
        Event event;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (events.empty()) break;
            event = events.front();
            events.pop_front();
            changed.notify_all();
        }
        switch (event.type) {
        case Type::Output: game_ui_output(ui, event.text.c_str()); break;
        case Type::Input: phase = 2; game_ui_waiting(ui); break;
        case Type::Save: phase = 3; game_ui_choose_slot(ui, true); break;
        case Type::Restore: phase = 4; game_ui_choose_slot(ui, false); break;
        case Type::SaveResult: game_ui_save_result(ui, event.text == "1"); break;
        case Type::Finished: phase = 5; game_ui_finished(ui, event.text.c_str()); break;
        }
    }
    lv_tick_inc(ms);
    lv_timer_handler();
}
void sim_game_pointer(int x, int y, int down)
{
    pointer.x = x; pointer.y = y; pressed = down != 0;
}
void sim_game_keyboard_action(unsigned action, char character)
{
    if (action <= static_cast<unsigned>(GameKeyboardAction::Enter)) {
        game_ui_keyboard_action(ui, static_cast<GameKeyboardAction>(action), character);
    }
}
int sim_game_phase() { return phase; }
int sim_game_awaiting_response() { return game_ui_awaiting_response(ui); }
unsigned sim_game_yields() { return yield_count.load(); }
const char *sim_game_text() { return game_ui_text(ui); }
const char *sim_game_input() { return game_ui_input(ui); }
const char *sim_game_input_placeholder()
{
    return lv_textarea_get_placeholder_text(lv_obj_get_child(lv_screen_active(), 1));
}
void sim_game_output(const char *text) { game_ui_output(ui, text); }
int sim_game_text_fits()
{
    lv_obj_update_layout(lv_screen_active());
    lv_obj_t *reading = lv_obj_get_child(lv_screen_active(), 0);
    lv_obj_t *input = lv_obj_get_child(lv_screen_active(), 1);
    lv_area_t text_area, input_area;
    lv_obj_get_coords(reading, &text_area);
    lv_obj_get_coords(input, &input_area);
    return text_area.y2 < input_area.y1 &&
           lv_obj_get_style_text_font(reading, LV_PART_MAIN) == &lv_font_montserrat_24 &&
           lv_obj_get_style_text_font(input, LV_PART_MAIN) == &lv_font_montserrat_24;
}
const uint8_t *sim_game_frame() { return rgb; }
void sim_game_slot_rect(unsigned slot, int *rect) { game_ui_slot_rect(ui, slot, rect); }
void sim_game_sleep_screen(int visible) { game_ui_sleep_screen(ui, visible != 0); }
int sim_game_slot_has_border()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_t *modal = lv_obj_get_child(lv_obj_get_child(screen, -1), 0);
    return lv_obj_get_style_border_width(modal, LV_PART_MAIN) >= 2 &&
           lv_color_to_u32(lv_obj_get_style_border_color(modal, LV_PART_MAIN)) ==
               lv_color_to_u32(lv_color_black());
}
int sim_game_dialog_fits()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_update_layout(screen);
    lv_obj_t *modal = lv_obj_get_child(lv_obj_get_child(screen, -1), 0);
    lv_obj_t *heading = lv_obj_get_child(modal, 0);
    if (lv_obj_get_style_text_font(heading, LV_PART_MAIN) != &lv_font_montserrat_24) return 0;
    lv_area_t bounds;
    lv_obj_get_coords(modal, &bounds);
    for (uint32_t i = 0; i < lv_obj_get_child_count(modal); ++i) {
        lv_obj_t *child = lv_obj_get_child(modal, i);
        lv_area_t area;
        lv_obj_get_coords(child, &area);
        if (area.x1 < bounds.x1 || area.y1 < bounds.y1 ||
            area.x2 > bounds.x2 || area.y2 > bounds.y2) return 0;
        if (i != 0) {
            lv_area_t text;
            lv_obj_get_content_coords(child, &area);
            lv_obj_get_coords(lv_obj_get_child(child, 0), &text);
            if (text.x1 < area.x1 || text.y1 < area.y1 ||
                text.x2 > area.x2 || text.y2 > area.y2) return 0;
        }
    }
    return 1;
}
void sim_game_close()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
        changed.notify_all();
    }
    if (interpreter.joinable()) interpreter.join();
}
}
