#include "game_storage.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace {
constexpr std::size_t max_stories = 24;
constexpr std::size_t max_name = 80;

bool safe_story_name(const char *name)
{
    const std::size_t n = std::strlen(name);
    if (n < 4 || n > max_name || name[0] == '.') return false;
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (c < 32 || c > 126 || c == '/' || c == '\\' || c == ':') return false;
    }
    return name[n - 3] == '.' && (name[n - 2] == 'z' || name[n - 2] == 'Z') &&
           name[n - 1] == '3';
}

bool exists(const std::string &path, bool &present)
{
    struct stat info = {};
    if (stat(path.c_str(), &info) == 0) {
        present = true;
        return true;
    }
    present = false;
    return errno == ENOENT;
}

bool publish_new_file(const std::string &temp, const std::string &target)
{
#ifdef ESP_PLATFORM
    // FatFs f_rename rejects an existing destination.
    return std::rename(temp.c_str(), target.c_str()) == 0;
#else
    // POSIX rename replaces an existing destination; link does not.
    if (link(temp.c_str(), target.c_str()) != 0) return false;
    std::remove(temp.c_str());
    return true;
#endif
}
}

StoryScan scan_stories(const std::string &directory)
{
    StoryScan result;
    DIR *dir = opendir(directory.c_str());
    if (!dir) {
        result.message = "Cannot open /games. Insert FAT card with /games/*.z3 and restart.";
        return result;
    }
    bool truncated = false;
    bool failed = false;
    unsigned scanned = 0;
    while (true) {
        errno = 0;
        const dirent *entry = readdir(dir);
        if (!entry) {
            failed = errno != 0;
            break;
        }
        if (++scanned > 256) {
            truncated = true;
            break;
        }
        if (!safe_story_name(entry->d_name)) continue;
        const std::string name(entry->d_name);
        const std::string path = directory + "/" + name;
        struct stat info = {};
        if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) ||
            info.st_size < 64 || info.st_size > 128 * 1024) continue;
        std::FILE *file = std::fopen(path.c_str(), "rb");
        if (!file) continue;
        const int version = std::fgetc(file);
        const bool ok = std::fclose(file) == 0;
        if (!ok || version != 3) continue;
        auto where = std::lower_bound(result.names.begin(), result.names.end(), name);
        result.names.insert(where, name);
        if (result.names.size() > max_stories) {
            result.names.pop_back();
            truncated = true;
        }
    }
    closedir(dir);
    if (failed) result.message = "Card read error. Restart with card inserted.";
    else if (result.names.empty()) result.message = "No readable V3 .z3 files in /games.";
    else if (truncated) result.message = "List limited: first 256 entries, up to 24 stories.";
    else result.message = "Choose a V3 story";
    return result;
}

GameStorage::GameStorage(std::string story_path) : story_path_(std::move(story_path)) {}

std::string GameStorage::slot_path(unsigned slot, bool temporary) const
{
    return story_path_ + (temporary ? ".part" : ".save") + std::to_string(slot);
}

bool GameStorage::prepare_save(unsigned slot, std::string &path, std::string &error)
{
    if (slot < 1 || slot > 3 || !pending_temp_.empty()) {
        error = "Invalid save request.";
        return false;
    }
    const std::string final = slot_path(slot, false);
    const std::string temp = slot_path(slot, true);
    bool present;
    if (!exists(final, present)) {
        error = "Cannot check save slot; card error.";
        return false;
    }
    if (present) {
        error = "Slot occupied. Choose an empty slot; no overwrite.";
        return false;
    }
    const int fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) {
        error = "Cannot create temporary save (card full, removed, or .part exists).";
        return false;
    }
    if (close(fd) != 0) {
        std::remove(temp.c_str());
        error = "Cannot close temporary save.";
        return false;
    }
    pending_temp_ = temp;
    pending_final_ = final;
    path = temp;
    return true;
}

bool GameStorage::finish_save(bool success, std::string &error, bool card_available)
{
    if (pending_temp_.empty()) {
        error = "No pending save.";
        return false;
    }
    if (!card_available) {
        pending_temp_.clear();
        pending_final_.clear();
        error = "Card removed; temporary file may remain. Restart.";
        return false;
    }
    bool present = true;
    if (success && (!exists(pending_final_, present) || present ||
                    !publish_new_file(pending_temp_, pending_final_))) {
        success = false;
    }
    if (!success) {
        std::remove(pending_temp_.c_str());
        error = "Save failed; existing slots were not replaced.";
    }
    pending_temp_.clear();
    pending_final_.clear();
    return success;
}

bool GameStorage::restore_path(unsigned slot, std::string &path, std::string &error) const
{
    if (slot < 1 || slot > 3) {
        error = "Invalid restore slot.";
        return false;
    }
    path = slot_path(slot, false);
    bool present;
    if (!exists(path, present) || !present) {
        error = "Save slot missing or card unavailable.";
        return false;
    }
    return true;
}
