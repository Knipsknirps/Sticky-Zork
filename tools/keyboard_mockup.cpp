#include "canvas.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int width = 800;
constexpr int height = 480;
constexpr int row_bytes = (width + 31) / 32 * 4;

void text(Canvas &canvas, int x, int y, const std::string &value, int scale = 2,
          GrayLevel color = GrayLevel::Black)
{
    canvas.draw_text(x, y, value.c_str(), static_cast<uint8_t>(scale), color);
}

void button(Canvas &canvas, int x, int y, int w, int h, const std::string &label,
            int scale = 2, bool selected = false)
{
    if (selected) {
        canvas.fill_rect(x, y, w, h, GrayLevel::Black);
    } else {
        canvas.draw_rect(x, y, w, h);
        canvas.draw_rect(x + 1, y + 1, w - 2, h - 2);
    }
    const int text_width = static_cast<int>(label.size()) * 6 * scale - scale;
    text(canvas, x + (w - text_width) / 2, y + (h - 7 * scale) / 2,
         label, scale, selected ? GrayLevel::White : GrayLevel::Black);
}

void row(Canvas &canvas, int x, int y, const std::string &characters)
{
    for (char character : characters) {
        button(canvas, x, y, 52, 43, std::string(1, character), 3);
        x += 57;
    }
}

void page(Canvas &canvas, int layer)
{
    canvas.clear();
    canvas.draw_rect(0, 0, width, height);
    canvas.fill_rect(0, 0, width, 38, GrayLevel::Black);
    text(canvas, 14, 11, "STICKY ZORK", 2, GrayLevel::White);
    text(canvas, 568, 11, "KEYBOARD", 2, GrayLevel::White);
    canvas.draw_line(621, 38, 621, 479);
    button(canvas, 682, 77, 49, 41, "N");
    button(canvas, 631, 121, 49, 41, "W");
    button(canvas, 733, 121, 49, 41, "E");
    button(canvas, 682, 165, 49, 41, "S");
    button(canvas, 631, 220, 74, 43, "UP");
    button(canvas, 708, 220, 74, 43, "DOWN");
    button(canvas, 631, 355, 151, 46, "HIDE");
    button(canvas, 631, 412, 151, 48, "MENU");

    text(canvas, 20, 52, "There is a wooden chest near the door.", 2);
    text(canvas, 20, 80, "> examine chest", 2);
    text(canvas, 20, 108, "The chest is locked.", 2);
    canvas.draw_rect(15, 147, 592, 39);
    text(canvas, 24, 159, "> open chest", 2);
    // The caret is deliberately inside the command, not at its end.
    canvas.draw_line(24 + 6 * 2 * 6, 155, 24 + 6 * 2 * 6, 177);

    if (layer == 0) {
        row(canvas, 20, 210, "qwertyuiop");
        row(canvas, 48, 260, "asdfghjkl");
        button(canvas, 20, 310, 78, 43, "SHIFT", 2);
        row(canvas, 102, 310, "zxcvbnm");
        button(canvas, 501, 310, 89, 43, "<- BS", 2);
    } else {
        row(canvas, 20, 210, layer == 1 ? "1234567890" : "[]{}#%^*+=");
        row(canvas, 20, 260, layer == 1 ? "-/:;()$&@\"" : "_\\|~<>`");
        button(canvas, 20, 310, 78, 43, layer == 1 ? "#+=" : "123", 2);
        row(canvas, 102, 310, layer == 1 ? ".,?!'" : ".,?!'");
        button(canvas, 501, 310, 89, 43, "<- BS", 2);
    }
    button(canvas, 20, 360, 78, 43, layer == 0 ? "?123" : "ABC", 2);
    button(canvas, 102, 360, 52, 43, ",", 3);
    button(canvas, 158, 360, 220, 43, "SPACE", 2);
    button(canvas, 382, 360, 52, 43, ".", 3);
    button(canvas, 438, 360, 152, 43, "ENTER", 2, true);
}

void put16(std::ostream &out, uint16_t value)
{
    out.put(static_cast<char>(value & 0xff));
    out.put(static_cast<char>((value >> 8) & 0xff));
}

void put32(std::ostream &out, uint32_t value)
{
    put16(out, static_cast<uint16_t>(value));
    put16(out, static_cast<uint16_t>(value >> 16));
}

void save_bmp(const Canvas &canvas, const std::filesystem::path &path)
{
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Cannot open " + path.string());
    }
    out.write("BM", 2);
    put32(out, 62 + row_bytes * height);
    put32(out, 0);
    put32(out, 62);
    put32(out, 40);
    put32(out, width);
    put32(out, height);
    put16(out, 1);
    put16(out, 1);
    put32(out, 0);
    put32(out, row_bytes * height);
    put32(out, 0);
    put32(out, 0);
    put32(out, 2);
    put32(out, 2);
    put32(out, 0);
    put32(out, 0x00ffffff);
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < row_bytes * 8; x += 8) {
            uint8_t byte = 0;
            for (int bit = 0; bit < 8; ++bit) {
                if (x + bit >= width || canvas.pixel_at(x + bit, y) == GrayLevel::White) {
                    byte |= static_cast<uint8_t>(0x80U >> bit);
                }
            }
            out.put(static_cast<char>(byte));
        }
    }
    if (!out) {
        throw std::runtime_error("Cannot write " + path.string());
    }
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2) {
        std::cerr << "Usage: keyboard_mockup OUTPUT_DIRECTORY\n";
        return 1;
    }
    try {
        const std::filesystem::path output(argv[1]);
        std::filesystem::create_directories(output);
        std::vector<uint8_t> pixels(width * height / 4);
        Canvas canvas(width, height, pixels.data(), pixels.size());
        const std::array<const char *, 3> filenames = {
            "02-keyboard.bmp", "02-keyboard-numbers.bmp", "02-keyboard-symbols.bmp"};
        for (int layer = 0; layer < static_cast<int>(filenames.size()); ++layer) {
            page(canvas, layer);
            save_bmp(canvas, output / filenames[layer]);
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
