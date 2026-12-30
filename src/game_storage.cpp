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
    unsigned rejected = 0;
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
            info.st_size < 64 || info.st_size > 128 * 1024) {
            ++rejected;
            continue;
        }
        std::FILE *file = std::fopen(path.c_str(), "rb");
        if (!file) {
            ++rejected;
            continue;
        }
        const int version = std::fgetc(file);
        const bool ok = std::fclose(file) == 0;
        if (!ok || version != 3) {
            ++rejected;
            continue;
        }
        auto where = std::lower_bound(result.names.begin(), result.names.end(), name);
        result.names.insert(where, name);
        if (result.names.size() > max_stories) {
            result.names.pop_back();
            truncated = true;
        }
    }
    closedir(dir);
    if (failed) result.message = "Card read error. Restart with card inserted.";
    else {
        if (result.names.empty()) result.message = "No readable V3 .z3 files in /games.";
        else result.message = "Choose a V3 story.";
        if (truncated) result.message += " List limited.";
        if (rejected) result.message += " Skipped " + std::to_string(rejected) + " invalid/unreadable .z3 file(s).";
    }
    return result;
}

GameStorage::GameStorage(std::string story_path) : story_path_(std::move(story_path)) {}

std::string GameStorage::slot_path(unsigned slot, bool temporary) const
{
    return story_path_ + (temporary ? ".part" : ".save") + std::to_string(slot);
}

SlotState GameStorage::slot_state(unsigned slot) const
{
    if (slot < 1 || slot > 3) return SlotState::Error;
    bool present;
    const std::string backup = story_path_ + ".bak" + std::to_string(slot);
    if (!exists(backup, present)) return SlotState::Error;
    if (present) return SlotState::Recovery;
    if (!exists(slot_path(slot, true), present)) return SlotState::Error;
    if (present) return SlotState::Recovery;
    struct stat info = {};
    if (stat(slot_path(slot, false).c_str(), &info) == 0) {
        return S_ISREG(info.st_mode) ? SlotState::Occupied : SlotState::Error;
    }
    return errno == ENOENT ? SlotState::Empty : SlotState::Error;
}

bool GameStorage::prepare_save(unsigned slot, std::string &path, std::string &error, bool overwrite)
{
    error.clear();
    if (slot < 1 || slot > 3 || !pending_temp_.empty()) {
        error = "Invalid save request.";
        return false;
    }
    const std::string final = slot_path(slot, false);
    const std::string temp = slot_path(slot, true);
    const SlotState state = slot_state(slot);
    if (state == SlotState::Error) {
        error = "Cannot check save slot; card error.";
        return false;
    }
    if (state == SlotState::Recovery) {
        error = "Slot has .part or .bak file; inspect on a computer.";
        return false;
    }
    if (state == SlotState::Occupied && !overwrite) {
        error = "Slot occupied. Overwrite confirmation required.";
        return false;
    }
    if (state == SlotState::Empty && overwrite) {
        error = "Slot changed; choose again.";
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
    pending_backup_ = story_path_ + ".bak" + std::to_string(slot);
    pending_overwrite_ = overwrite;
    path = temp;
    return true;
}

bool GameStorage::finish_save(bool success, std::string &error, bool card_available)
{
    error.clear();
    if (pending_temp_.empty()) {
        error = "No pending save.";
        return false;
    }
    if (!card_available) {
        pending_temp_.clear();
        pending_final_.clear();
        pending_backup_.clear();
        pending_overwrite_ = false;
        error = "Card removed; temporary file may remain. Restart.";
        return false;
    }
    bool present = true, backup_present = true, backed_up = false;
    if (success && pending_overwrite_) {
        if (!exists(pending_backup_, backup_present) || backup_present ||
            !exists(pending_final_, present) || !present ||
            !publish_new_file(pending_final_, pending_backup_)) {
            success = false;
        } else {
            backed_up = true;
        }
    }
    if (success && (!exists(pending_final_, present) || present ||
                    !publish_new_file(pending_temp_, pending_final_))) {
        success = false;
    }
    if (backed_up) {
        if (success) {
            if (std::remove(pending_backup_.c_str()) != 0)
                error = "Save completed; backup retained. Inspect card.";
        } else if (!publish_new_file(pending_backup_, pending_final_)) {
            error = "Save failed; previous save retained as .bak. Inspect card.";
        }
    }
    if (!success) {
        std::remove(pending_temp_.c_str());
        if (error.empty()) error = "Save failed; existing save was not replaced.";
    }
    pending_temp_.clear();
    pending_final_.clear();
    pending_backup_.clear();
    pending_overwrite_ = false;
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
