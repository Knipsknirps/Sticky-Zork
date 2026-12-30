#pragma once

#include <string>
#include <vector>

struct StoryScan {
    std::vector<std::string> names;
    std::string message;
};

enum class SlotState { Empty, Occupied, Recovery, Error };

// The UI shows at most this many entries; paths are confined to this directory.
StoryScan scan_stories(const std::string &directory);

class GameStorage {
public:
    explicit GameStorage(std::string story_path);
    SlotState slot_state(unsigned slot) const;
    bool prepare_save(unsigned slot, std::string &path, std::string &error, bool overwrite = false);
    bool finish_save(bool success, std::string &error, bool card_available = true);
    bool restore_path(unsigned slot, std::string &path, std::string &error) const;

private:
    std::string slot_path(unsigned slot, bool temporary) const;
    std::string story_path_;
    std::string pending_temp_;
    std::string pending_final_;
    std::string pending_backup_;
    bool pending_overwrite_ = false;
};
