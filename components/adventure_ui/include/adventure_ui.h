#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

class AdventureUiModel {
public:
    static constexpr std::size_t kMaxHistoryLines = 128;
    static constexpr std::size_t kMaxCommandLength = 78;

    AdventureUiModel();

    bool append_text(std::string_view text, std::size_t columns);
    using MeasureText = std::size_t (*)(std::string_view, void *);
    bool append_text_fitted(std::string_view text, std::size_t width, MeasureText measure, void *context);
    std::vector<std::string> visible_lines(std::size_t count) const;
    void scroll_older(std::size_t amount, std::size_t visible_line_count);
    void scroll_newer(std::size_t amount);

    bool append_command_character(char character);
    bool erase_command_character();
    void set_command_cursor(std::size_t position);
    std::size_t command_cursor() const;
    std::string take_command();
    std::string_view command() const;

    std::size_t history_line_count() const;

private:
    void start_new_line();
    void trim_history();

    std::vector<std::string> lines_;
    std::size_t scroll_offset_ = 0;
    std::string command_;
    std::size_t command_cursor_ = 0;
};
