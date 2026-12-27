#include "adventure_ui.h"

#include <algorithm>
#include <utility>

AdventureUiModel::AdventureUiModel() : lines_(1) {}

bool AdventureUiModel::append_text(std::string_view text, std::size_t columns)
{
    return append_text_fitted(text, columns, nullptr, nullptr);
}

bool AdventureUiModel::append_text_fitted(std::string_view text, std::size_t width,
                                          MeasureText measure, void *context)
{
    if (width == 0) {
        return false;
    }

    for (const char character : text) {
        if (character == '\r') {
            continue;
        }
        if (character == '\n') {
            start_new_line();
            continue;
        }

        std::string &line = lines_.back();
        line.push_back(character);
        const std::size_t measured = measure ? measure(line, context) : line.size();
        if (line.size() > 1 && measured > width) {
            line.pop_back();
            if (character == ' ') {
                start_new_line();
                continue;
            }

            const std::size_t last_space = line.rfind(' ');
            if (last_space != std::string::npos) {
                const std::string remainder = line.substr(last_space + 1);
                line.resize(last_space);
                start_new_line();
                lines_.back() = remainder;
            } else {
                start_new_line();
            }
            lines_.back().push_back(character);
        }
    }
    return true;
}

std::vector<std::string> AdventureUiModel::visible_lines(std::size_t count) const
{
    if (count == 0 || lines_.empty()) {
        return {};
    }

    const std::size_t end = lines_.size() - scroll_offset_;
    const std::size_t start = end > count ? end - count : 0;
    return {lines_.begin() + start, lines_.begin() + end};
}

void AdventureUiModel::scroll_older(std::size_t amount, std::size_t visible_line_count)
{
    if (visible_line_count == 0) {
        return;
    }
    if (lines_.size() <= visible_line_count) {
        scroll_offset_ = 0;
        return;
    }

    const std::size_t max_offset = lines_.size() - visible_line_count;
    scroll_offset_ = std::min(scroll_offset_, max_offset);
    scroll_offset_ += std::min(amount, max_offset - scroll_offset_);
}

void AdventureUiModel::scroll_newer(std::size_t amount)
{
    scroll_offset_ -= std::min(amount, scroll_offset_);
}

bool AdventureUiModel::append_command_character(char character)
{
    if (character < 0x20 || character > 0x7e || command_.size() >= kMaxCommandLength) {
        return false;
    }

    command_.insert(command_.begin() + command_cursor_, character);
    ++command_cursor_;
    return true;
}

bool AdventureUiModel::erase_command_character()
{
    if (command_cursor_ == 0) {
        return false;
    }

    command_.erase(command_cursor_ - 1, 1);
    --command_cursor_;
    return true;
}

void AdventureUiModel::set_command_cursor(std::size_t position)
{
    command_cursor_ = std::min(position, command_.size());
}

std::size_t AdventureUiModel::command_cursor() const
{
    return command_cursor_;
}

std::string AdventureUiModel::take_command()
{
    std::string submitted = std::move(command_);
    command_.clear();
    command_cursor_ = 0;
    scroll_offset_ = 0;
    return submitted;
}

std::string_view AdventureUiModel::command() const
{
    return command_;
}

std::size_t AdventureUiModel::history_line_count() const
{
    return lines_.size();
}

void AdventureUiModel::start_new_line()
{
    if (scroll_offset_ > 0) {
        ++scroll_offset_;
    }
    lines_.emplace_back();
    trim_history();
}

void AdventureUiModel::trim_history()
{
    if (lines_.size() <= kMaxHistoryLines) {
        return;
    }

    const std::size_t excess = lines_.size() - kMaxHistoryLines;
    lines_.erase(lines_.begin(), lines_.begin() + excess);
    scroll_offset_ = std::min(scroll_offset_, lines_.size() - 1);
}
