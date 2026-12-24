// The chunks of Rise of the Tomb Raider's 32x32x32 colour table, at the
// addresses of a replay whose background flickered (volume_chunks.h).
#include "volume_chunks.h"
#include <cstdio>

int main()
{
    int bad = 0;
    volume_chunks::Chain chain;
    const auto want = [&](uint64_t frame, uint32_t at, uint32_t base, uint32_t z) {
        const uint32_t got = chain.Place(frame, at, 0x8000, 32);
        if (got != z || chain.base != base)
        {
            std::printf("frame %llu %08X: %08X slice %u, not %08X slice %u\n", (unsigned long long)frame, at,
                        chain.base, got, base, z);
            bad = 1;
        }
    };
    for (uint32_t i = 0; i < 4; i++) // eight resolves a chunk, the same address
        for (int slice = 0; slice < 8; slice++) want(3, 0x1CFEE000 + i * 0x8000, 0x1CFEE000, i * 8);
    // The next frame's table starts inside the last one's range.
    for (uint32_t i = 0; i < 4; i++) want(5, 0x1CFE6000 + i * 0x8000, 0x1CFE6000, i * 8);
    // A second table right behind a full one is its own.
    want(5, 0x1D006000, 0x1D006000, 0);
    std::puts(bad ? "volume chunks FAILED" : "volume chunks ok");
    return bad;
}
