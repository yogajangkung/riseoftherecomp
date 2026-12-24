// Which vertex fetches the translator says are made by an index the program
// works out (shader::Translation::vertexFetchComputed, T_COMPUTED_FETCHES):
// a bone's or a placement's matrix, of which the draw's own vertices say
// nothing. The renderer copies the whole buffer for those, and only for
// those. The program is written here, not a title's.
#include "shader_translator.h"

#include <cstdio>
#include <iterator>

namespace
{
    // vfetch r<to>.xyzw, r<from>.x, vf<slot>: four floats a vertex.
    constexpr uint32_t Fetch(uint32_t to, uint32_t from, uint32_t slot)
    {
        return from << 5 | to << 12 | 1u << 19 | (slot / 3) << 20 | (slot % 3) << 25;
    }
    constexpr uint32_t kAs = 0x688 | 38u << 16, kStride = 4;

    bool g_ok = true;

    bool Computed(uint32_t to, uint32_t from, uint32_t slot)
    {
        // alloc position; exec_end 1, 3 (two fetches, then an ALU);
        // vf95 by the vertex's index into r<to>; vf<slot> by r<from>.x;
        // max position.xyzw, r0, r0.
        const uint32_t program[12] = {
            0x00000000, 0x3001C200, 0x20000005,
            Fetch(to, 0, 95), kAs, kStride,
            Fetch(2, from, slot), kAs, kStride,
            0xC80F803E, 0x00000000, 0xE2000000,
        };
        const shader::Translation t = shader::Translate(shader::Type::Vertex, program, std::size(program));
        // vf95 always goes by the vertex's own index.
        if (!t.ok || (t.vertexFetchComputed[95 / 32] >> (95 % 32) & 1)) g_ok = false;
        return (t.vertexFetchComputed[slot / 32] >> (slot % 32) & 1);
    }
}

int main()
{
    const bool plain = !Computed(1, 0, 93);      // r0.x is still the vertex's index
    const bool other = Computed(1, 1, 93);       // by a register that was fetched
    const bool over = Computed(0, 0, 93);        // by r0.x, fetched over
    const bool ok = g_ok && plain && other && over;
    std::printf("%s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
