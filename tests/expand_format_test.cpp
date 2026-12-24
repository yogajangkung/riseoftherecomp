// The Xenos texture formats 27 to 29 (16_EXPAND to 16_16_16_16_EXPAND) hold half
// floats and are sampled as 30 to 32 are: Rise of the Tomb Raider's sky is a
// 16_16_16_16_EXPAND picture, and was black while they had no host format.
#include "texture_formats.h"

#include <cstdio>

int main()
{
    bool ok = true;
    for (uint32_t expand = 27; expand <= 29; expand++)
        ok = ok && vk::formats::VulkanFormatFor(expand) != 0 &&
             vk::formats::VulkanFormatFor(expand) == vk::formats::VulkanFormatFor(expand + 3) &&
             vk::formats::HostSwizzleFor(expand) == vk::formats::HostSwizzleFor(expand + 3);
    std::printf("%s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
