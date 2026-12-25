#pragma once

#include <array>
#include <string_view>

enum class StoryId {
    ZorkI,
    ZorkII,
    ZorkIII,
};

struct StoryDescriptor {
    StoryId id;
    std::string_view title;
    std::string_view file_name;
};

const std::array<StoryDescriptor, 3> &story_catalog();
