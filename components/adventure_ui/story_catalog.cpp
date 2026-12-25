#include "story_catalog.h"

const std::array<StoryDescriptor, 3> &story_catalog()
{
    static constexpr std::array<StoryDescriptor, 3> stories{{
        {StoryId::ZorkI, "Zork I", "zork1.z3"},
        {StoryId::ZorkII, "Zork II", "zork2.z3"},
        {StoryId::ZorkIII, "Zork III", "zork3.z3"},
    }};
    return stories;
}
