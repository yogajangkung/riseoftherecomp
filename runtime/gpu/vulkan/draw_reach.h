#pragma once
#include "xenos_ucode.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// Whether a draw can touch the picture at all, worked out before the GPU is
// given it. The title sends whole meshes that lie outside the view -- in Rise
// of the Tomb Raider's snow, 60 draws and two vertices in five of each of the
// two largest passes -- and the GPU runs the vertex program over all of them
// to throw every triangle away.
//
// The part of a vertex program that makes the position is found once
// (Find), and is only accepted where the position is an affine function of
// what one fetch reads for the vertex: a matrix out of the constants, or out
// of a second buffer by an index the vertex carries. The image of a box is
// then inside the hull of its corners' images, so corners that are all beyond
// one side of the view say that every vertex is. Whatever is not recognised
// is drawn.
namespace vk::reach
{
    using namespace xenos;

    struct Input
    {
        uint32_t slot = 0, stride = 0, format = 0, swizzle = 0;
        int32_t offset = 0, exponent = 0;
        bool isSigned = false, isInteger = false;
        bool operator==(const Input&) const = default;
    };

    struct Step
    {
        enum class Kind : uint8_t { Vertex, Matrix, Alu } kind = Kind::Alu;
        uint8_t mask = 0;
        Input input;            // Vertex, Matrix
        Alu alu;                // Alu; of a fetch, only VectorDest
    };

    constexpr uint8_t kAsked = 0xB;     // the components of the position looked at: x, y, w

    struct Program
    {
        bool ok = false;
        std::vector<Step> steps;
        Input position;             // what the box is made of
        uint8_t positionMask = 0;   // the components of the destination it fills
        Input index;                // where the matrix's index is, if there is one
        uint8_t indexComponent = 0;
        bool indexed = false;
    };

    inline uint32_t FormatWords(uint32_t format)
    {
        switch (format)
        {
        case 6: case 7: case 25: return 1;
        case 26: return 2;
        case 57: return 3;
        case 38: return 4;
        default: return 0;
        }
    }

    // One fetch as shader::Translate decodes it, from dwords in host order.
    inline bool Decode(const Input& in, const uint32_t* words, float out[4])
    {
        float raw[4] = {};
        const auto field = [&](uint32_t word, uint32_t at, uint32_t width) {
            const uint32_t bits = (word >> at) & ((1u << width) - 1);
            float value;
            if (in.isSigned) value = float(int32_t(bits << (32 - width)) >> (32 - width));
            else             value = float(bits);
            if (!in.isInteger)
            {
                value *= 1.0f / float(in.isSigned ? (1u << (width - 1)) - 1 : (1u << width) - 1);
                if (in.isSigned) value = std::max(value, -1.0f);
            }
            return value;
        };
        switch (in.format)
        {
        case 6:  for (uint32_t i = 0; i < 4; i++) raw[i] = field(words[0], i * 8, 8); break;
        case 7:  for (uint32_t i = 0; i < 4; i++) raw[i] = field(words[0], i * 10, i == 3 ? 2 : 10); break;
        case 25: for (uint32_t i = 0; i < 2; i++) raw[i] = field(words[0], i * 16, 16); break;
        case 26: for (uint32_t i = 0; i < 4; i++) raw[i] = field(words[i / 2], (i & 1) * 16, 16); break;
        case 57: for (uint32_t i = 0; i < 3; i++) raw[i] = std::bit_cast<float>(words[i]); break;
        case 38: for (uint32_t i = 0; i < 4; i++) raw[i] = std::bit_cast<float>(words[i]); break;
        default: return false;
        }
        for (uint32_t c = 0; c < 4; c++)
        {
            const uint32_t select = (in.swizzle >> (3 * c)) & 7;
            out[c] = select < 4 ? (in.exponent ? std::ldexp(raw[select], in.exponent) : raw[select]) : select == 5 ? 1.0f : 0.0f;
        }
        return true;
    }

    inline Program Find(const uint32_t* words, size_t count)
    {
        Program none, found;
        struct Op { bool fetch; Alu alu; Fetch get; Input input; };
        std::vector<Op> ops;
        bool ended = false;
        Input full;
        uint32_t fullSource = 0, fullComponent = 0;
        bool haveFull = false;
        std::vector<std::pair<uint32_t, uint32_t>> sources;   // the index register and component of each op
        for (size_t i = 0; i + 3 <= count && !ended; i += 3)
        {
            ControlFlow pair[2];
            UnpackControlFlow(words[i], words[i + 1], words[i + 2], pair[0], pair[1]);
            for (const ControlFlow& cf : pair)
            {
                if (ended) break;
                switch (cf.Opcode())
                {
                case ControlFlowOpcode::Nop:
                case ControlFlowOpcode::Alloc:
                case ControlFlowOpcode::MarkVsFetchDone:
                    continue;
                case ControlFlowOpcode::Exec:
                case ControlFlowOpcode::ExecEnd:
                    break;
                default:
                    return none;            // a branch, a loop or a condition
                }
                for (uint32_t n = 0; n < cf.Count(); n++)
                {
                    const size_t at = size_t(cf.Address() + n) * 3;
                    if (at + 3 > count) return none;
                    Op op{};
                    op.fetch = cf.IsFetch(n);
                    std::pair<uint32_t, uint32_t> source{};
                    if (op.fetch)
                    {
                        op.get = { words[at], words[at + 1], words[at + 2] };
                        if (op.get.IsPredicated()) return none;
                        if (op.get.Opcode() == FetchOpcode::VertexFetch)
                        {
                            const Fetch& f = op.get;
                            if (!f.IsMiniFetch())
                            {
                                full.slot = f.VertexFetchSlot();
                                full.stride = f.Stride();
                                fullSource = f.SourceRegister();
                                fullComponent = f.SourceComponent();
                                haveFull = true;
                            }
                            if (!haveFull) return none;
                            op.input = { full.slot, full.stride, f.VertexFormat(), f.DestSwizzle(), f.Offset(),
                                         f.ExponentAdjust(), f.SignedComponents(), f.IntegerComponents() };
                            source = { fullSource, fullComponent };
                        }
                    }
                    else
                    {
                        op.alu = { words[at], words[at + 1], words[at + 2] };
                        // A register found at run time could be any of them.
                        if (op.alu.VectorDestRelative() && !op.alu.IsExport()) return none;
                        if (op.alu.ScalarDestRelative() && !op.alu.IsExport()) return none;
                    }
                    ops.push_back(op);
                    sources.push_back(source);
                }
                ended = cf.IsEnd();
            }
        }
        if (!ended) return none;

        // Backwards from the position: which components of which registers it
        // is made of, and the instructions that make them.
        uint8_t live[64] = {};
        bool matrix = false;
        uint32_t matrixRegister = 0, matrixComponent = 0;
        uint8_t exported = 0;
        for (size_t i = ops.size(); i-- > 0;)
        {
            const Op& op = ops[i];
            if (op.fetch)
            {
                uint8_t written = 0;
                const uint32_t to = op.get.DestRegister();
                for (uint32_t c = 0; c < 4; c++)
                    if (op.get.DestComponent(c) < 6) written |= 1u << c;
                const uint8_t wanted = live[to] & written;
                if (!wanted) continue;
                if (op.get.Opcode() != FetchOpcode::VertexFetch || !op.get.MustBeOne()) return none;
                live[to] &= ~written;
                bool reads = false;
                for (uint32_t c = 0; c < 4; c++)
                    if ((wanted >> c & 1) && op.get.DestComponent(c) < 4) reads = true;
                if (reads && !FormatWords(op.input.format)) return none;
                Step step;
                step.mask = wanted;
                step.input = op.input;
                step.alu.w0 = to;           // the register, where an Alu has it
                const auto [from, component] = sources[i];
                // The vertex's own index is what r0.x starts as; whether that
                // is still there shows once everything before is seen.
                bool rewritten = false;
                for (size_t k = 0; k < i && !rewritten; k++)
                {
                    const Op& before = ops[k];
                    if (before.fetch)
                        rewritten = before.get.DestRegister() == from && before.get.DestComponent(component) < 6;
                    else if (!before.alu.IsExport())
                        rewritten = (before.alu.VectorDest() == from && (before.alu.VectorWriteMask() >> component & 1)) ||
                                    (before.alu.ScalarDest() == from && (before.alu.ScalarWriteMask() >> component & 1));
                }
                if (!rewritten)
                {
                    if (from != 0 || component != 0) return none;
                    step.kind = Step::Kind::Vertex;
                }
                else
                {
                    if (matrix && (matrixRegister != from || matrixComponent != component)) return none;
                    matrix = true;
                    matrixRegister = from;
                    matrixComponent = component;
                    live[from] |= 1u << component;
                    step.kind = Step::Kind::Matrix;
                }
                found.steps.push_back(step);
                continue;
            }

            const Alu& alu = op.alu;
            uint8_t wanted = 0;
            if (alu.IsExport())
            {
                // x, y and w: the depth is not asked about (Beyond), and
                // some programs make it on its own, in the scalar half.
                if (alu.VectorDest() != 62) continue;
                if (alu.ScalarWriteMask() & kAsked) return none;
                wanted = alu.VectorWriteMask() & kAsked;
                if (exported & wanted) return none;
                exported |= wanted;
            }
            else
            {
                if (alu.ScalarWriteMask() & live[alu.ScalarDest()])
                    return none;            // made by the scalar half
                wanted = alu.VectorWriteMask() & live[alu.VectorDest()];
                live[alu.VectorDest()] &= ~wanted;
            }
            if (!wanted) continue;
            if (alu.IsPredicated() || alu.VectorClamp()) return none;
            uint32_t operands = 0;
            switch (alu.Vector())
            {
            case VectorOpcode::Add: case VectorOpcode::Mul: case VectorOpcode::Dp4: case VectorOpcode::Dp3:
                operands = 2; break;
            case VectorOpcode::Max: case VectorOpcode::Min:
                // A move, which is the larger of a thing and itself.
                if (alu.SourceRegister(1) != alu.SourceRegister(2) || alu.SourceSwizzle(1) != alu.SourceSwizzle(2) ||
                    alu.SourceNegate(1) != alu.SourceNegate(2) || alu.SourceIsTemp(1) != alu.SourceIsTemp(2))
                    return none;
                operands = 1; break;
            case VectorOpcode::Mad: case VectorOpcode::CndEq: case VectorOpcode::CndGe: case VectorOpcode::CndGt:
                operands = 3; break;
            default: return none;
            }
            const uint8_t each = alu.Vector() == VectorOpcode::Dp4 ? 0xF : alu.Vector() == VectorOpcode::Dp3 ? 0x7 : wanted;
            for (uint32_t s = 1; s <= operands; s++)
            {
                if (alu.SourceIsTemp(s))
                {
                    if (alu.SourceRegister(s) & 0xC0) return none;      // relative or absolute
                    for (uint32_t c = 0; c < 4; c++)
                        if (each >> c & 1)
                            live[alu.SourceRegister(s)] |= 1u << alu.SwizzledComponent(alu.SourceSwizzle(s), c);
                }
                else if (alu.AbsoluteConstants() || alu.SourceConstantIsAddressed(s)) return none;
            }
            Step step;
            step.mask = wanted;
            step.alu = alu;
            found.steps.push_back(step);
        }
        if (exported != kAsked) return none;
        for (uint8_t left : live) if (left) return none;
        std::reverse(found.steps.begin(), found.steps.end());

        // Forwards: what varies with the vertex, and that nothing multiplies
        // two such things or chooses by one.
        uint8_t varies[64] = {}, index[64] = {};
        bool havePosition = false;
        for (Step& step : found.steps)
        {
            if (step.kind == Step::Kind::Vertex)
            {
                const uint32_t to = step.alu.VectorDest();
                if (matrix && to == matrixRegister && (step.mask >> matrixComponent & 1))
                {
                    if (step.mask != 1u << matrixComponent || found.indexed) return none;
                    found.indexed = true;
                    found.index = step.input;
                    found.indexComponent = uint8_t(matrixComponent);
                    index[to] |= step.mask;
                    varies[to] &= ~step.mask;
                    continue;
                }
                if (havePosition) return none;
                havePosition = true;
                found.position = step.input;
                found.positionMask = step.mask;
                index[to] &= ~step.mask;
                varies[to] |= step.mask;
                continue;
            }
            if (step.kind == Step::Kind::Matrix)
            {
                const uint32_t to = step.alu.VectorDest();
                varies[to] &= ~step.mask;
                index[to] &= ~step.mask;
                continue;
            }
            const Alu& alu = step.alu;
            const auto varying = [&](uint32_t s, uint32_t c) {
                return alu.SourceIsTemp(s) &&
                       (varies[alu.SourceRegister(s)] >> alu.SwizzledComponent(alu.SourceSwizzle(s), c) & 1);
            };
            uint8_t result = 0;
            const VectorOpcode what = alu.Vector();
            const bool dot = what == VectorOpcode::Dp4 || what == VectorOpcode::Dp3;
            for (uint32_t c = 0; c < 4; c++)
            {
                if (dot ? (c >= (what == VectorOpcode::Dp4 ? 4u : 3u)) : !(step.mask >> c & 1)) continue;
                const bool a = varying(1, c), b = what != VectorOpcode::Max && what != VectorOpcode::Min && varying(2, c);
                bool any = a || b;
                if ((dot || what == VectorOpcode::Mul || what == VectorOpcode::Mad) && a && b) return none;
                if (what == VectorOpcode::Mad) any |= varying(3, c);
                if (what == VectorOpcode::CndEq || what == VectorOpcode::CndGe || what == VectorOpcode::CndGt)
                {
                    if (a) return none;
                    any = b || varying(3, c);
                }
                if (any) result |= dot ? step.mask : uint8_t(1u << c);
            }
            if (!alu.IsExport())
            {
                varies[alu.VectorDest()] = uint8_t((varies[alu.VectorDest()] & ~step.mask) | result);
                index[alu.VectorDest()] &= ~step.mask;
            }
        }
        // The index and the position are read from one place, vertex by vertex.
        if (!havePosition || matrix != found.indexed) return none;
        if (found.indexed && (found.index.slot != found.position.slot || found.index.stride != found.position.stride))
            return none;
        if (!found.position.stride) return none;
        found.ok = true;
        return found;
    }

    // What the vertices with one matrix index reach, in what the fetch gives.
    struct Box
    {
        uint32_t index = 0;
        float low[4], high[4];
    };

    inline uint32_t HostOrder(uint32_t word, uint32_t endian)
    {
        switch (endian)
        {
        case 1: return ((word & 0x00FF00FFu) << 8) | ((word >> 8) & 0x00FF00FFu);
        case 2: return __builtin_bswap32(word);
        case 3: return (word << 16) | (word >> 16);
        default: return word;
        }
    }

    inline bool Get(const Input& in, const uint8_t* at, uint32_t endian, float out[4])
    {
        uint32_t words[4] = {};
        const uint32_t count = FormatWords(in.format);
        std::memcpy(words, at, count * 4);
        for (uint32_t i = 0; i < count; i++) words[i] = HostOrder(words[i], endian);
        return Decode(in, words, out);
    }

    constexpr uint32_t kMostBoxes = 256;

    // `vertices` is the first of `count`. False where a value is no number, or
    // the indices are more than are worth asking about.
    inline bool Boxes(const Program& program, const uint8_t* vertices, uint32_t count, uint32_t endian,
                      std::vector<Box>& boxes)
    {
        boxes.clear();
        size_t last = 0;
        const size_t stride = size_t(program.position.stride) * 4;
        for (uint32_t v = 0; v < count; v++, vertices += stride)
        {
            float p[4], n[4];
            if (!Get(program.position, vertices + int64_t(program.position.offset) * 4, endian, p)) return false;
            for (float value : p) if (!std::isfinite(value)) return false;
            uint32_t index = 0;
            if (program.indexed)
            {
                if (!Get(program.index, vertices + int64_t(program.index.offset) * 4, endian, n)) return false;
                const float value = n[program.indexComponent];
                if (!(value >= 0.0f && value < 65536.0f)) return false;
                index = uint32_t(value);
            }
            if (last >= boxes.size() || boxes[last].index != index)
                for (last = 0; last < boxes.size() && boxes[last].index != index;) last++;
            if (last == boxes.size())
            {
                if (boxes.size() == kMostBoxes) return false;
                Box box;
                box.index = index;
                std::copy(p, p + 4, box.low);
                std::copy(p, p + 4, box.high);
                boxes.push_back(box);
                continue;
            }
            for (uint32_t c = 0; c < 4; c++)
            {
                boxes[last].low[c] = std::min(boxes[last].low[c], p[c]);
                boxes[last].high[c] = std::max(boxes[last].high[c], p[c]);
            }
        }
        return !boxes.empty();
    }

    // A mesh in one box again as the boxes of the cells its vertices are in,
    // four a side: a long wall that lies across the box's diagonal has
    // corners in view that none of it is near.
    inline void Divide(const Program& program, const uint8_t* vertices, uint32_t count, uint32_t endian,
                       std::vector<Box>& boxes)
    {
        if (boxes.size() != 1 || count < 32) return;
        const Box whole = boxes[0];
        uint32_t cellOf[256];
        std::fill(std::begin(cellOf), std::end(cellOf), ~0u);
        std::vector<Box> cells;
        const size_t stride = size_t(program.position.stride) * 4;
        for (uint32_t v = 0; v < count; v++, vertices += stride)
        {
            float p[4];
            Get(program.position, vertices + int64_t(program.position.offset) * 4, endian, p);
            uint32_t cell = 0;
            for (uint32_t c = 0; c < 4; c++)
            {
                const float across = whole.high[c] - whole.low[c];
                if (!(program.positionMask >> c & 1) || !(across > 0.0f)) continue;
                cell |= std::min(uint32_t((p[c] - whole.low[c]) / across * 4.0f), 3u) << (2 * c);
            }
            if (cellOf[cell] == ~0u)
            {
                cellOf[cell] = uint32_t(cells.size());
                Box box;
                box.index = whole.index;
                std::copy(p, p + 4, box.low);
                std::copy(p, p + 4, box.high);
                cells.push_back(box);
                continue;
            }
            Box& box = cells[cellOf[cell]];
            for (uint32_t c = 0; c < 4; c++)
            {
                box.low[c] = std::min(box.low[c], p[c]);
                box.high[c] = std::max(box.high[c], p[c]);
            }
        }
        boxes = std::move(cells);
    }

    // A number the position's fetch goes into: `of` times each component the
    // fetch gives, and the last on its own. `size` is the same with every term
    // taken without its sign: the GPU's rounding is a few parts in 2^24 of
    // what that comes to.
    struct Sum
    {
        double of[5], size[5];
    };

    // The clip position's x, y and w over the vertices with one matrix index.
    // False where `matrix` has no answer.
    template <typename Constant, typename Matrix>
    bool ClipOf(const Program& program, uint32_t index, Constant&& constant, Matrix&& matrix, Sum clip[4])
    {
        Sum value[64][4];
        for (const Step& step : program.steps)
        {
            const uint32_t to = step.alu.VectorDest();
            if (step.kind != Step::Kind::Alu)
            {
                if (step.kind == Step::Kind::Vertex && program.indexed && step.input == program.index) continue;
                float got[4] = {};
                const bool varies = step.kind == Step::Kind::Vertex;
                if (!varies && !matrix(step.input, index, got)) return false;
                for (uint32_t c = 0; c < 4; c++)
                {
                    if (!(step.mask >> c & 1)) continue;
                    Sum& into = value[to][c];
                    into = {};
                    if (varies) into.of[c] = into.size[c] = 1.0;
                    else        into.of[4] = got[c], into.size[4] = std::fabs(double(got[c]));
                }
                continue;
            }
            const Alu& alu = step.alu;
            const VectorOpcode what = alu.Vector();
            const auto in = [&](uint32_t s, uint32_t c) {
                const uint32_t k = alu.SwizzledComponent(alu.SourceSwizzle(s), c), from = alu.SourceRegister(s);
                Sum got;
                if (alu.SourceIsTemp(s)) got = value[from & 63][k];
                else
                {
                    got = {};
                    got.of[4] = constant(from)[k];
                    got.size[4] = std::fabs(got.of[4]);
                }
                if (alu.SourceNegate(s)) for (double& of : got.of) of = -of;
                return got;
            };
            // One of the two is the same at every vertex (Find).
            const auto times = [](const Sum& a, const Sum& b) {
                Sum out;
                for (uint32_t i = 0; i < 4; i++)
                {
                    out.of[i] = a.of[i] * b.of[4] + a.of[4] * b.of[i];
                    out.size[i] = a.size[i] * b.size[4] + a.size[4] * b.size[i];
                }
                out.of[4] = a.of[4] * b.of[4];
                out.size[4] = a.size[4] * b.size[4];
                return out;
            };
            const auto plus = [](Sum a, const Sum& b) {
                for (uint32_t i = 0; i < 5; i++) a.of[i] += b.of[i], a.size[i] += b.size[i];
                return a;
            };
            Sum out[4];
            if (what == VectorOpcode::Dp4 || what == VectorOpcode::Dp3)
            {
                Sum total = times(in(1, 0), in(2, 0));
                for (uint32_t c = 1; c < (what == VectorOpcode::Dp4 ? 4u : 3u); c++)
                    total = plus(total, times(in(1, c), in(2, c)));
                for (Sum& each : out) each = total;
            }
            else
                for (uint32_t c = 0; c < 4; c++)
                {
                    if (!(step.mask >> c & 1)) continue;
                    switch (what)
                    {
                    case VectorOpcode::Add: out[c] = plus(in(1, c), in(2, c)); break;
                    case VectorOpcode::Mul: out[c] = times(in(1, c), in(2, c)); break;
                    case VectorOpcode::Mad: out[c] = plus(times(in(1, c), in(2, c)), in(3, c)); break;
                    case VectorOpcode::CndEq: out[c] = in(in(1, c).of[4] == 0.0 ? 2 : 3, c); break;
                    case VectorOpcode::CndGe: out[c] = in(in(1, c).of[4] >= 0.0 ? 2 : 3, c); break;
                    case VectorOpcode::CndGt: out[c] = in(in(1, c).of[4] > 0.0 ? 2 : 3, c); break;
                    default: out[c] = in(1, c); break;      // a move
                    }
                }
            Sum* const into = alu.IsExport() ? clip : value[to];
            for (uint32_t c = 0; c < 4; c++) if (step.mask >> c & 1) into[c] = out[c];
        }
        return true;
    }

    // `constant(n)` gives float constant n of the vertex window as four host
    // floats; `matrix(input, index, out)` what a fetch by that index reads, or
    // false. True when nothing the boxes hold can be in view: all of it is
    // surely beyond one same side of it -- left, right, bottom, top, or
    // behind the eye. Depth is left to the GPU.
    template <typename Constant, typename Matrix>
    bool Outside(const Program& program, const std::vector<Box>& boxes, Constant&& constant, Matrix&& matrix)
    {
        constexpr double kSlack = 1.0 / (1 << 17);
        constexpr uint32_t kSides = 5;
        double side[kSides][5], size[kSides][5];
        uint32_t together = boxes.empty() ? 0 : (1u << kSides) - 1;
        for (size_t b = 0; b < boxes.size(); b++)
        {
            const Box& box = boxes[b];
            if (!b || box.index != boxes[b - 1].index)
            {
                Sum clip[4];
                if (!ClipOf(program, box.index, constant, matrix, clip)) return false;
                for (uint32_t i = 0; i < 5; i++)
                {
                    const double w = clip[3].of[i], wide = clip[3].size[i];
                    side[0][i] = w + clip[0].of[i];
                    side[1][i] = w - clip[0].of[i];
                    side[2][i] = w + clip[1].of[i];
                    side[3][i] = w - clip[1].of[i];
                    side[4][i] = w;
                    size[0][i] = size[1][i] = wide + clip[0].size[i];
                    size[2][i] = size[3][i] = wide + clip[1].size[i];
                    size[4][i] = wide;
                }
            }
            for (uint32_t s = 0; s < kSides; s++)
            {
                if (!(together >> s & 1)) continue;
                // The most this side's distance comes to anywhere in the box.
                double most = side[s][4], sizes = size[s][4];
                for (uint32_t c = 0; c < 4; c++)
                {
                    if (!(program.positionMask >> c & 1)) continue;
                    const double low = box.low[c], high = box.high[c];
                    most += side[s][c] * (side[s][c] > 0.0 ? high : low);
                    sizes += size[s][c] * std::max(std::fabs(low), std::fabs(high));
                }
                if (!(most < -sizes * kSlack)) together &= ~(1u << s);
            }
            if (!together) return false;
        }
        return together != 0;
    }
}
