#include "game_storage.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
    assert(argc == 2);
    const fs::path root(argv[1]);
    fs::remove_all(root);
    fs::create_directories(root);
    auto file = [&](const char *name, char first) {
        std::ofstream out(root / name, std::ios::binary);
        out.put(first);
        out << std::string(63, '\0');
    };
    file("b.Z3", 3);
    file("a.z3", 3);
    file("bad.z3", 5);
    file("not-z3.txt", 3);
    {
        std::ofstream short_file(root / "short.z3", std::ios::binary);
        short_file.put(3);
        std::ofstream large_file(root / "large.z3", std::ios::binary);
        large_file.put(3);
        large_file.seekp(128 * 1024);
        large_file.put(0);
    }
    fs::create_directory(root / "directory.z3");
    const StoryScan scan = scan_stories(root.string());
    assert(scan.names.size() == 2);
    assert(scan.names[0] == "a.z3" && scan.names[1] == "b.Z3");
    assert(scan.message.find("Skipped 4 invalid/unreadable .z3") != std::string::npos);
    assert(scan_stories((root / "missing").string()).names.empty());
    {
        std::ofstream html(root / "zork2.z3", std::ios::binary);
        html << std::string(207369, '<');
    }
    file("Zork2.z3", 3);
    file("zork3.z3", 3);
    const StoryScan mixed = scan_stories(root.string());
    assert(mixed.names.size() == 4);
    assert(mixed.names[0] == "Zork2.z3" && mixed.names[3] == "zork3.z3");
    assert(mixed.message.find("Skipped 5 invalid/unreadable .z3") != std::string::npos);
    for (unsigned i = 0; i < 30; ++i) {
        const auto name = std::to_string(i) + ".z3";
        file(name.c_str(), 3);
    }
    const StoryScan limited = scan_stories(root.string());
    assert(limited.names.size() == 24);
    assert(limited.message.find("limited") != std::string::npos);

    GameStorage storage((root / "a.z3").string());
    std::string path, error;
    assert(!storage.restore_path(1, path, error));
    assert(!storage.prepare_save(0, path, error));
    assert(storage.prepare_save(1, path, error));
    assert(!storage.prepare_save(2, path, error));
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "old";
    }
    assert(storage.finish_save(true, error));
    assert(storage.restore_path(1, path, error));
    assert(!storage.prepare_save(1, path, error));
    assert(storage.slot_state(1) == SlotState::Occupied);
    assert(storage.slot_state(2) == SlotState::Empty);
    assert(!storage.prepare_save(2, path, error, true));
    assert(storage.prepare_save(1, path, error, true));
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "new";
    }
    assert(!storage.finish_save(false, error));
    {
        std::ifstream in(root / "a.z3.save1");
        std::string value;
        in >> value;
        assert(value == "old");
    }
    assert(storage.prepare_save(1, path, error, true));
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "new";
    }
    assert(storage.finish_save(true, error));
    {
        std::ifstream in(root / "a.z3.save1");
        std::string value;
        in >> value;
        assert(value == "new");
    }
    assert(!fs::exists(root / "a.z3.bak1"));
    file("a.z3.bak1", 'x');
    assert(storage.slot_state(1) == SlotState::Recovery);
    assert(!storage.prepare_save(1, path, error, true));
    fs::remove(root / "a.z3.bak1");
    assert(storage.prepare_save(1, path, error, true));
    file("a.z3.bak1", 'x');
    assert(!storage.finish_save(true, error));
    {
        std::ifstream in(root / "a.z3.save1");
        std::string value;
        in >> value;
        assert(value == "new");
    }
    assert(fs::exists(root / "a.z3.bak1"));
    fs::remove(root / "a.z3.bak1");
    fs::create_directory(root / "a.z3.save3");
    assert(storage.slot_state(3) == SlotState::Error);
    assert(!storage.prepare_save(3, path, error, true));
    fs::remove(root / "a.z3.save3");
    assert(storage.prepare_save(2, path, error));
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << "partial";
    }
    assert(!storage.finish_save(false, error));
    assert(!storage.restore_path(2, path, error));
    assert(storage.prepare_save(2, path, error));
    // A destination created while writing must not be overwritten.
    file("a.z3.save2", 'x');
    assert(!storage.finish_save(true, error));
    std::ifstream existing(root / "a.z3.save2");
    assert(existing.get() == 'x');
    assert(!fs::exists(root / "a.z3.part2"));
    file("a.z3.part3", 'x');
    assert(!storage.prepare_save(3, path, error));
    fs::remove(root / "a.z3.part3");
    assert(storage.prepare_save(3, path, error));
    assert(!storage.finish_save(false, error, false));
    assert(fs::exists(root / "a.z3.part3"));
    fs::remove_all(root);
}
