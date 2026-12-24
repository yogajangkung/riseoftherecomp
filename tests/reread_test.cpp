// A tiled k_8 texture and the k_8_8_8_8 in the same memory (reread.h): every
// texel has a place in the other, and there and back is where it started.
#include "reread.h"

#include <cstdio>

int main()
{
    constexpr uint32_t kWide = 640, kNarrow = 160, kHeight = 368;   // the ambient occlusion's
    const auto words = vk::reread::Table(false, kNarrow, kHeight), bytes = vk::reread::Table(true, kWide, kHeight);
    int failures = 0;
    for (uint32_t y = 0; y < kHeight; y++)
        for (uint32_t x = 0; x < kWide; x++)
        {
            const uint32_t in = bytes[(y * kWide + x) * 4];
            const uint32_t back = in == vk::reread::kNone ? in
                : words[(((in >> 14) & 0x3FFF) * kNarrow + (in & 0x3FFF)) * 4 + (in >> 28)];
            if (back != vk::reread::Entry(x, y, 0)) failures++;
        }
    // The first dword is ARGB: the k_8's first texel is its alpha.
    if (bytes[0] != vk::reread::Entry(0, 0, 3) || words[3] != vk::reread::Entry(0, 0, 0)) failures++;
    if (failures) std::printf("FAILED: %d texels do not come back\n", failures);
    return failures != 0;
}
