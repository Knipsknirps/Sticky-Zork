#include "io.h"
#include "screen.h"
#include "sticky_bridge.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#undef main

int bocfel_main(int argc, char **argv);

namespace {
std::string input, output, chosen_path;
std::size_t input_offset;
unsigned flush_count;
unsigned file_choices;
bool cancel_file;
sticky_bocfel::FilePurpose last_purpose;
sticky_bocfel::FileMode last_mode;

void set_word(std::vector<unsigned char> &story, std::size_t offset, unsigned value)
{
    story[offset] = value >> 8;
    story[offset + 1] = value & 255;
}

void create_story(const char *path)
{
    // A purpose-built V3 story: print, read, save and restore.
    std::vector<unsigned char> story(0x600, 0);
    story[0] = 3;
    set_word(story, 0x06, 0x450);
    set_word(story, 0x08, 0x420);
    set_word(story, 0x0a, 0x40);
    set_word(story, 0x0c, 0x80);
    set_word(story, 0x0e, 0x400);
    std::memcpy(&story[0x12], "260101", 6);
    set_word(story, 0x18, 0x480);
    set_word(story, 0x1a, story.size() / 2);
    story[0x300] = 30;
    story[0x340] = 8;
    story[0x421] = 4;
    const unsigned char code[] = {
        0xb2, 0x35, 0x51, 0xc6, 0x85, 0xbb, // print "hello"; new_line
        0xe4, 0x0f, 0x03, 0x00, 0x03, 0x40, // sread
        0xb5, 0xc4,                         // save: success skips the two quits
        0xba, 0xba,                         // save failure
        0xe4, 0x0f, 0x03, 0x00, 0x03, 0x40, // read r to restore or q to quit
        0xd0, 0x1f, 0x03, 0x00, 0x01, 0x10, // loadb text[1] into global 0
        0x41, 0x10, 'r', 0xc3,             // if global 0 == 'r', skip quit
        0xba,
        0xb6, 0xc2,                         // restore
        0xbe                                // invalid in V3 if restore failed
    };
    std::copy(std::begin(code), std::end(code), story.begin() + 0x450);
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(story.data()), story.size());
    assert(file.good());
}
}

namespace sticky_bocfel {
std::size_t read(void *buffer, std::size_t length)
{
    const auto count = std::min(length, input.size() - input_offset);
    std::memcpy(buffer, input.data() + input_offset, count);
    input_offset += count;
    return count;
}

std::size_t write(const void *buffer, std::size_t length)
{
    output.append(static_cast<const char *>(buffer), length);
    return length;
}

void flush() { ++flush_count; }

bool choose_file(FilePurpose purpose, FileMode mode, std::string &path)
{
    ++file_choices;
    last_purpose = purpose;
    last_mode = mode;
    path = chosen_path;
    return !cancel_file;
}
bool finish_save(bool success) { return success; }
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    chosen_path = argv[2];
    input = "look\n";
    auto line = IO::standard_in().readline();
    assert(std::string(line.begin(), line.end()) == "look");
    assert(flush_count != 0);
    try {
        IO::standard_in().readline();
        assert(false);
    } catch (const IO::EndOfFile &) {}
    IO::standard_out().putc(0x00e9);
    assert(output == "\xc3\xa9");
    show_message("bridge error %d", 42);
    assert(output.find("[bridge error 42]") != std::string::npos);

    {
        IO save(nullptr, IO::Mode::WriteOnly, IO::Purpose::Save);
        assert(last_purpose == sticky_bocfel::FilePurpose::Save);
        assert(last_mode == sticky_bocfel::FileMode::Write);
        save.write_exact("abc", 3);
    }
    {
        IO restore(nullptr, IO::Mode::ReadOnly, IO::Purpose::Save);
        assert(last_mode == sticky_bocfel::FileMode::Read);
        char bytes[3];
        restore.read_exact(bytes, sizeof(bytes));
        assert(std::memcmp(bytes, "abc", 3) == 0);
    }
    cancel_file = true;
    try {
        IO cancelled(nullptr, IO::Mode::WriteOnly, IO::Purpose::Save);
        assert(false);
    } catch (const IO::OpenError &) {}
    std::ifstream saved(chosen_path, std::ios::binary);
    assert(std::string(std::istreambuf_iterator<char>(saved), {}) == "abc");

    create_story(argv[1]);
    input = "look\nr\nq\n";
    input_offset = 0;
    output.clear();
    cancel_file = false;
    file_choices = 0;
    char program[] = "bocfel";
    char no_config[] = "-C";
    char *args[] = {program, no_config, argv[1], nullptr};
    assert(bocfel_main(3, args) == 0);
    assert(output.find("hello") != std::string::npos);
    assert(input_offset == input.size());
    assert(file_choices == 2);
    assert(last_mode == sticky_bocfel::FileMode::Read);
    std::ifstream quetzal(chosen_path, std::ios::binary);
    char header[12];
    quetzal.read(header, sizeof(header));
    assert(quetzal.gcount() == sizeof(header));
    assert(std::memcmp(header, "FORM", 4) == 0);
    assert(std::memcmp(header + 8, "IFZS", 4) == 0);
    std::remove(argv[1]);
    std::remove(argv[2]);
}
