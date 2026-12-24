#pragma once
#include <cstdint>

namespace volume_chunks
{
    // A volume filled a slice a resolve (RB_COPY_DEST_INFO's array bit), eight
    // slices to an address, each eight a chunk's bytes on from the last. Where
    // a volume begins is told by this frame's resolves alone: Rise of the Tomb
    // Raider moves its colour table every frame, so an address fetched before
    // says nothing about this one.
    // shortcut: the chunks of a volume have to be resolved in order.
    struct Chain
    {
        uint64_t frame = ~0ull;
        uint32_t base = 0, at = 0, z = 0;

        // The slice of the volume at `base` that the eight at `destination` start at.
        uint32_t Place(uint64_t now, uint32_t destination, uint32_t chunkBytes, uint32_t depth)
        {
            const bool same = frame == now && destination == at;
            const bool next = frame == now && destination == at + chunkBytes && z + 8 < depth;
            if (next) z += 8;
            else if (!same) { base = destination; z = 0; }
            frame = now;
            at = destination;
            return z;
        }
    };
}
