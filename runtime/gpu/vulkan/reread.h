#pragma once
#include <cstdint>
#include <vector>

#include "../texture.h"

// A tiled k_8 copy fetched as k_8_8_8_8 a quarter as wide, or the other way:
// the same memory, four texels of the one to a texel of the other. Rise of the
// Tomb Raider blurs its ambient occlusion so, four texels a pixel. The two are
// tiled differently, so where a texel's bytes come from is looked up.
namespace vk::reread
{
    constexpr uint32_t kNone = 0xFFFFFFFFu;

    // An entry: the texel of the copy, 14 bits each way, and its component.
    constexpr uint32_t Entry(uint32_t x, uint32_t y, uint32_t component) { return x | y << 14 | component << 28; }

    // For each texel of what is fetched, `width` by `height`, its four
    // components' entries. `bytes`: it is the k_8 (each component is then the
    // same); else the k_8_8_8_8. The latter's dwords are ARGB in memory, as
    // D3D has them: red is byte 1.
    inline std::vector<uint32_t> Table(bool bytes, uint32_t width, uint32_t height)
    {
        const uint32_t fromWidth = bytes ? width / 4 : width * 4;
        const uint32_t log2 = bytes ? 0 : 2, fromLog2 = bytes ? 2 : 0;
        const auto pitch = [](uint32_t of) { return (of + 31) & ~31u; };
        std::vector<uint32_t> at;   // by address: the copy's texel there
        for (uint32_t y = 0; y < height; y++)
            for (uint32_t x = 0; x < fromWidth; x++)
            {
                const uint32_t address = uint32_t(gpu::TiledOffset2D(int32_t(x), int32_t(y), pitch(fromWidth), fromLog2));
                if (at.size() <= address + 3) at.resize(address + 4, kNone);
                if (bytes)
                    for (uint32_t i = 0; i < 4; i++) at[address + i] = Entry(x, y, (i + 3) & 3);
                else at[address] = Entry(x, y, 0);
            }
        std::vector<uint32_t> table(size_t(width) * height * 4, kNone);
        for (uint32_t y = 0; y < height; y++)
            for (uint32_t x = 0; x < width; x++)
            {
                const uint32_t address = uint32_t(gpu::TiledOffset2D(int32_t(x), int32_t(y), pitch(width), log2));
                for (uint32_t i = 0; i < 4; i++)
                {
                    const uint32_t byte = bytes ? address : address + ((i + 1) & 3);
                    if (byte < at.size()) table[(size_t(y) * width + x) * 4 + i] = at[byte];
                }
            }
        return table;
    }
}
