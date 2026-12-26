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
    fs::create_directory(root / "directory.z3");
    const StoryScan scan = scan_stories(root.string());
    assert(scan.names.size() == 2);
    assert(scan.names[0] == "a.z3" && scan.names[1] == "b.Z3");
    assert(scan_stories((root / "missing").string()).names.empty());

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
