#include "adventure_ui.h"
#include "story_catalog.h"

#include <cassert>

static std::size_t wide_letters(std::string_view text, void *)
{
    std::size_t width = 0;
    for (char c : text) width += c == 'W' ? 3 : 1;
    return width;
}

int main()
{
    AdventureUiModel proportional;
    assert(proportional.append_text_fitted("ii WW W", 5, wide_letters, nullptr));
    const auto fitted = proportional.visible_lines(5);
    assert(fitted.size() == 4);
    assert(fitted[0] == "ii" && fitted[1] == "W" && fitted[2] == "W" && fitted[3] == "W");
    for (const auto &line : fitted) assert(wide_letters(line, nullptr) <= 5);
    AdventureUiModel ui;
    assert(ui.append_text("Look around the room.", 10));
    const auto wrapped = ui.visible_lines(4);
    assert(wrapped.size() == 3);
    assert(wrapped[0] == "Look");
    assert(wrapped[1] == "around the");
    assert(wrapped[2] == "room.");

    assert(ui.append_text("\nA brass lantern is here.", 12));
    ui.scroll_older(5, 2);
    assert(ui.visible_lines(2).front() == "Look");
    ui.scroll_older(1, 99);
    assert(ui.visible_lines(99).front() == "Look");
    assert(ui.visible_lines(99).size() == ui.history_line_count());
    ui.scroll_newer(5);
    assert(ui.visible_lines(2).back() == "here.");

    assert(ui.append_command_character('t'));
    assert(ui.append_command_character('a'));
    assert(ui.erase_command_character());
    assert(ui.command() == "t");
    assert(ui.take_command() == "t");
    assert(ui.command().empty());
    assert(!ui.erase_command_character());
    assert(!ui.append_command_character('\n'));

    for (char c : std::string("open chest")) {
        assert(ui.append_command_character(c));
    }
    ui.set_command_cursor(4);
    assert(ui.command_cursor() == 4);
    assert(ui.erase_command_character());
    assert(ui.command() == "ope chest");
    assert(ui.append_command_character('n'));
    assert(ui.command() == "open chest");
    ui.set_command_cursor(0);
    assert(!ui.erase_command_character());
    ui.set_command_cursor(999);
    assert(ui.command_cursor() == ui.command().size());
    assert(ui.take_command() == "open chest");
    assert(ui.command_cursor() == 0);

    for (std::size_t i = 0; i < AdventureUiModel::kMaxCommandLength; ++i) {
        assert(ui.append_command_character('x'));
    }
    assert(!ui.append_command_character('x'));

    for (std::size_t i = 0; i < AdventureUiModel::kMaxHistoryLines + 20; ++i) {
        assert(ui.append_text("\n", 10));
    }
    assert(ui.history_line_count() == AdventureUiModel::kMaxHistoryLines);

    AdventureUiModel scrolling;
    for (std::size_t i = 0; i < AdventureUiModel::kMaxHistoryLines; ++i) {
        assert(scrolling.append_text(std::to_string(i) + "\n", 10));
    }
    scrolling.scroll_older(10, 3);
    const auto before_append = scrolling.visible_lines(3);
    assert(scrolling.append_text("next\n", 10));
    assert(scrolling.visible_lines(3) == before_append);
    scrolling.scroll_older(1000, 3);
    assert(scrolling.append_text("last\n", 10));
    assert(!scrolling.visible_lines(3).empty());

    assert(!ui.append_text("invalid", 0));

    const auto &stories = story_catalog();
    assert(stories.size() == 3);
    assert(stories[0].file_name == "zork1.z3");
    assert(stories[2].file_name == "zork3.z3");
}
