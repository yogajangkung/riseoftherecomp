// Which draws are left out because nothing of them can be on the screen
// (runtime/gpu/vulkan/draw_reach.h): the vertex programs whose position is
// understood, and that a draw is only called outside when every one of its
// vertices is, taken through the same arithmetic one by one.
#include "draw_reach.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;

    void Check(bool ok, const std::string& what)
    {
        if (ok) return;
        g_failures++;
        std::printf("FAILED: %s\n", what.c_str());
    }

    using namespace vk::reach;

    struct Words { std::vector<uint32_t> w; };

    // A program of one exec: control flow in the first three dwords.
    std::vector<uint32_t> Assemble(const std::vector<Words>& ops, uint32_t fetches, uint32_t opcode = 2)
    {
        const uint32_t sequence = fetches;
        const uint32_t w0 = 1u | uint32_t(ops.size()) << 12 | sequence << 16;
        std::vector<uint32_t> out{ w0, opcode << 12, 0 };
        for (const Words& op : ops) out.insert(out.end(), op.w.begin(), op.w.end());
        return out;
    }

    // vfetch r<to>, r<from>.<component>, vf95: 32_32_32_32_FLOAT or 32_32_32_FLOAT (w = 1).
    Words VertexFetch(uint32_t to, uint32_t from, uint32_t component, uint32_t format, uint32_t stride,
                      uint32_t offset, uint32_t swizzle, bool mini = false, bool integer = false, uint32_t select = 2)
    {
        return { { from << 5 | to << 12 | 1u << 19 | 31u << 20 | select << 25 | component << 30,
                   swizzle | (integer ? 1u << 13 : 0) | format << 16 | (mini ? 1u << 30 : 0),
                   stride | offset << 8 } };
    }
    constexpr uint32_t kXyzw = 0 | 1 << 3 | 2 << 6 | 3 << 9, kXyz1 = 0 | 1 << 3 | 2 << 6 | 5 << 9;
    constexpr uint32_t kOnlyW = 7 | 7 << 3 | 7 << 6 | 0 << 9;

    struct Source { bool temp; uint32_t reg; uint32_t swizzle = 0; };
    // The swizzle that gives one component four times.
    uint32_t All(uint32_t k)
    {
        uint32_t s = 0;
        for (uint32_t c = 0; c < 4; c++) s |= ((k - c) & 3) << (2 * c);
        return s;
    }
    Words Vector(VectorOpcode op, bool exports, uint32_t to, uint32_t mask, Source a, Source b, Source c = { true, 0 })
    {
        return { { to | (exports ? 1u << 15 : 0) | mask << 16 | 50u << 26,
                   a.swizzle << 16 | b.swizzle << 8 | c.swizzle,
                   a.reg << 16 | b.reg << 8 | c.reg | uint32_t(op) << 24 |
                       uint32_t(a.temp) << 31 | uint32_t(b.temp) << 30 | uint32_t(c.temp) << 29 } };
    }

    // position = x * c0 + y * c1 + z * c2 + c3, over a register `at`.
    std::vector<Words> Transform(uint32_t at)
    {
        return { Vector(VectorOpcode::Mad, false, 2, 0xF, { true, at, All(2) }, { false, 2 }, { false, 3 }),
                 Vector(VectorOpcode::Mad, false, 2, 0xF, { true, at, All(1) }, { false, 1 }, { true, 2 }),
                 Vector(VectorOpcode::Mad, true, 62, 0xF, { true, at, All(0) }, { false, 0 }, { true, 2 }) };
    }

    struct Scene
    {
        float constants[256][4]{};
        std::vector<float> rows;        // sixteen floats an index, three rows of four used
        std::vector<uint32_t> vertices; // four dwords each: x y z, index
    };

    bool Ask(const Program& program, const std::vector<Box>& boxes, const Scene& scene)
    {
        return Outside(program, boxes, [&](uint32_t n) { return scene.constants[n]; },
                       [&](const Input& in, uint32_t index, float out[4]) {
                           const size_t at = size_t(index) * in.stride + in.offset;
                           if (at + 4 > scene.rows.size()) return false;
                           return Get(in, reinterpret_cast<const uint8_t*>(&scene.rows[at]), 0, out);
                       });
    }

    // Every vertex worked out in the open: all beyond one side?
    bool Truly(const Scene& scene, bool indexed)
    {
        uint32_t together = 31;
        for (size_t v = 0; v < scene.vertices.size(); v += 4)
        {
            double p[4] = { std::bit_cast<float>(scene.vertices[v]), std::bit_cast<float>(scene.vertices[v + 1]),
                            std::bit_cast<float>(scene.vertices[v + 2]), 1.0 };
            if (indexed)
            {
                double moved[4] = { 0, 0, 0, 1 };
                const float* rows = &scene.rows[size_t(scene.vertices[v + 3] & 0xFF) * 16];
                for (int i = 0; i < 3; i++)
                    for (int c = 0; c < 4; c++) moved[i] += rows[i * 4 + c] * p[c];
                std::copy(moved, moved + 4, p);
            }
            double clip[4];
            for (int c = 0; c < 4; c++)
                clip[c] = p[0] * scene.constants[0][c] + p[1] * scene.constants[1][c] +
                          p[2] * scene.constants[2][c] + scene.constants[3][c];
            uint32_t sides = 0;
            if (clip[0] < -clip[3]) sides |= 1;
            if (clip[0] > clip[3]) sides |= 2;
            if (clip[1] < -clip[3]) sides |= 4;
            if (clip[1] > clip[3]) sides |= 8;
            if (clip[3] < 0) sides |= 16;
            together &= sides;
        }
        return together != 0;
    }
}

int main()
{
    // The vertex's own position through a matrix of constants.
    std::vector<Words> plain{ VertexFetch(1, 0, 0, 57, 4, 0, kXyz1) };
    for (const Words& op : Transform(1)) plain.push_back(op);
    const std::vector<uint32_t> plainCode = Assemble(plain, 1);
    const Program simple = Find(plainCode.data(), plainCode.size());
    Check(simple.ok && !simple.indexed && simple.position.stride == 4 && simple.position.slot == 95,
          "a position through a matrix of constants is understood");

    // Through a matrix the vertex names first.
    std::vector<uint32_t> namedCode{ 2u | 6u << 12 | 0x155u << 16, 1u << 12 | (2u + 6) << 16 | 0, 0 };
    {
        // Two execs: six instructions, then four.
        const uint32_t a0 = 2u | 6u << 12 | (0x155u) << 16;             // five fetches and an operation
        const uint32_t b0 = 8u | 5u << 12, b1 = 2u << 12;
        namedCode = { a0, 1u << 12 | (b0 & 0xFFFF) << 16, b0 >> 16 | b1 << 16, 0, 0, 0 };
        std::vector<Words> ops{
            VertexFetch(1, 0, 0, 57, 4, 0, kXyz1),
            VertexFetch(3, 0, 0, 6, 4, 3, kOnlyW, true, true),
            VertexFetch(4, 3, 3, 38, 16, 0, kXyzw, false, false, 1),
            VertexFetch(5, 3, 3, 38, 16, 4, kXyzw, true),
            VertexFetch(6, 3, 3, 38, 16, 8, kXyzw, true),
            Vector(VectorOpcode::Dp4, false, 7, 1, { true, 4 }, { true, 1 }),
            Vector(VectorOpcode::Dp4, false, 7, 2, { true, 5 }, { true, 1 }),
            Vector(VectorOpcode::Dp4, false, 7, 4, { true, 6 }, { true, 1 }) };
        for (const Words& op : Transform(7)) ops.push_back(op);
        for (const Words& op : ops) namedCode.insert(namedCode.end(), op.w.begin(), op.w.end());
    }
    const Program named = Find(namedCode.data(), namedCode.size());
    Check(named.ok && named.indexed && named.indexComponent == 3, "a matrix by an index of the vertex's is understood");

    // What is not: a condition, the position times itself, a register found
    // at run time, a program cut short.
    {
        const std::vector<uint32_t> conditional = Assemble(plain, 1, 4);
        Check(!Find(conditional.data(), conditional.size()).ok, "a conditional exec is left alone");
        std::vector<Words> square{ plain[0], Vector(VectorOpcode::Mul, true, 62, 0xF, { true, 1 }, { true, 1 }) };
        const std::vector<uint32_t> squareCode = Assemble(square, 1);
        Check(!Find(squareCode.data(), squareCode.size()).ok, "a position squared is left alone");
        std::vector<Words> relative = plain;
        relative[1].w[0] |= 1u << 6;
        const std::vector<uint32_t> relativeCode = Assemble(relative, 1);
        Check(!Find(relativeCode.data(), relativeCode.size()).ok, "a register found at run time is left alone");
        std::vector<Words> addressed = plain;
        addressed[1].w[1] |= 1u << 31;
        const std::vector<uint32_t> addressedCode = Assemble(addressed, 1);
        Check(!Find(addressedCode.data(), addressedCode.size()).ok, "a constant found at run time is left alone");
        Check(!Find(plainCode.data(), 6).ok, "a program cut short is left alone");
        std::vector<Words> partial = plain;
        partial.back().w[0] &= ~(8u << 16);
        const std::vector<uint32_t> partialCode = Assemble(partial, 1);
        Check(!Find(partialCode.data(), partialCode.size()).ok, "a position without its w is left alone");
    }

    // Random meshes before a random camera: never outside when one by one
    // they are not, and most that are, found.
    std::mt19937 random(1);
    std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
    uint32_t outside = 0, foundOutside = 0;
    for (uint32_t round = 0; round < 20000; round++)
    {
        const bool indexed = round & 1;
        const Program& program = indexed ? named : simple;
        if (!program.ok) break;
        Scene scene;
        for (int i = 0; i < 4; i++)
            for (int c = 0; c < 4; c++) scene.constants[i][c] = unit(random) * (i == 3 ? 20.0f : 1.0f);
        scene.rows.assign(16 * 4, 0.0f);
        for (float& value : scene.rows) value = unit(random) * 2.0f;
        const float middle[3] = { unit(random) * 30, unit(random) * 30, unit(random) * 30 };
        const float size[3] = { unit(random) * 8, unit(random) * 8, unit(random) * 8 };
        const uint32_t count = 3 + random() % 80;
        for (uint32_t v = 0; v < count; v++)
        {
            for (int c = 0; c < 3; c++)
                scene.vertices.push_back(std::bit_cast<uint32_t>(middle[c] + size[c] * unit(random)));
            scene.vertices.push_back(random() % 4);
        }
        std::vector<Box> boxes;
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(scene.vertices.data());
        if (!Boxes(program, bytes, count, 0, boxes)) { Check(false, "the vertices are read"); break; }
        Divide(program, bytes, count, 0, boxes);
        const bool said = Ask(program, boxes, scene), truly = Truly(scene, indexed);
        if (said && !truly) { Check(false, "a draw with something in view was left out"); break; }
        outside += truly;
        foundOutside += said;
    }
    Check(outside > 1000 && foundOutside * 10 > outside * 7,
          "most draws outside are found: " + std::to_string(foundOutside) + " of " + std::to_string(outside));

    // Not a number anywhere: drawn.
    {
        Scene scene;
        scene.vertices = { 0x7FC00000u, 0, 0, 0 };
        std::vector<Box> boxes;
        Check(!Boxes(simple, reinterpret_cast<const uint8_t*>(scene.vertices.data()), 1, 0, boxes),
              "a vertex that is no number is not boxed");
        scene.vertices = { 0, 0, 0, 0 };
        Check(Boxes(simple, reinterpret_cast<const uint8_t*>(scene.vertices.data()), 1, 0, boxes), "a point is boxed");
        for (auto& row : scene.constants) for (float& value : row) value = std::bit_cast<float>(0x7FC00000u);
        Check(!Ask(simple, boxes, scene), "constants that are no number leave the draw in");
        Check(HostOrder(0x11223344u, 2) == 0x44332211u && HostOrder(0x11223344u, 1) == 0x22114433u &&
                  HostOrder(0x11223344u, 3) == 0x33441122u, "the console's byte orders");
    }

    std::printf(g_failures ? "%d failed\n" : "all passed\n", g_failures);
    return g_failures != 0;
}
