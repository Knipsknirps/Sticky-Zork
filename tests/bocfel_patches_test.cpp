#include <algorithm>
#include <cassert>
#include <cstring>
#include <string>
#include <vector>

#include "../components/bocfel/patches.cpp"

Header header{};
uint8_t *memory;
uint32_t memory_size;

std::string rtrim(const std::string &value)
{
    const auto end = value.find_last_not_of(" \t\r\n");
    return end == std::string::npos ? "" : value.substr(0, end + 1);
}

template <size_t N>
void validate_table(const Patch (&patches)[N])
{
    for (const auto &patch : patches) {
        for (const auto &replacement : patch.replacements) {
            assert(replacement.in.size() == replacement.n);
            assert(replacement.out.size() == replacement.n);
        }
    }
}

int main()
{
    validate_table(base_patches);
    validate_table(v6_patches);
    std::vector<uint8_t> story(0x40000, 0);
    memory = story.data();
    memory_size = story.size();
    header.static_start = 0x400;

    header.release = 107;
    header.checksum = 0x2871;
    std::memcpy(header.serial, "870430", 6);
    const uint8_t original[] = {0x31, 0x0c, 0x77};
    const uint8_t expected[] = {0x51, 0x77, 0x0c};
    std::copy(std::begin(original), std::end(original), memory + 0xe3fe);
    header.checksum++;
    apply_patches();
    assert(std::memcmp(memory + 0xe3fe, original, sizeof original) == 0);
    header.checksum--;
    apply_patches();
    assert(std::memcmp(memory + 0xe3fe, expected, sizeof expected) == 0);

    const auto &v6 = v6_patches[0];
    const auto &replacement = *v6.replacements.begin();
    header.release = v6.release;
    header.checksum = v6.checksum;
    std::memcpy(header.serial, v6.serial, sizeof header.serial);
    std::copy(replacement.in.begin(), replacement.in.end(), memory + replacement.addr);
    apply_v6_patches();
    assert(std::memcmp(memory + replacement.addr, replacement.out.begin(), replacement.n) == 0);

    std::copy(std::begin(original), std::end(original), memory + 0xe3fe);
    apply_user_patch("0xe3fe 3 [0x31, 0x0c, 0x77] [0x51, 0x77, 0x0c]");
    assert(std::memcmp(memory + 0xe3fe, expected, sizeof expected) == 0);
    try {
        apply_user_patch("0xffffffff 1 0x00 0x01");
        assert(false);
    } catch (const PatchStatus::NotFound &) {}
}
