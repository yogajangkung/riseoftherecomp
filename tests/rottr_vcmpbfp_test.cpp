// PpcVcmpbfpRc (runtime/recomp/ppc_extra_instructions.cpp) against the definition of vcmpbfp., word by word:
// bounds, NaN, infinities, a negative bound, denormals, registers shared. Needs ppc_rottr/ (tools/recomp_rottr.sh):
//   clang++ -std=c++20 -msse4.1 -DROTTR_TITLE=1 -Ippc_rottr -IXenonRecomp/thirdparty/simde \
//       tests/rottr_vcmpbfp_test.cpp runtime/recomp/ppc_extra_instructions.cpp
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "ppc_config.h"
#include "ppc_context.h"

extern "C" uint8_t* mw2_guest_base() { return nullptr; }
void PpcVcmpbfpRc(PPCVRegister&, PPCVRegister&, PPCVRegister&, PPCCRRegister&);

static uint32_t Wanted(uint32_t a, uint32_t b)
{
    const auto value = [](uint32_t bits) {
        if (!(bits & 0x7F800000)) bits &= 0x80000000;    // the vector unit's denormal is nought
        float f; std::memcpy(&f, &bits, 4); return f;
    };
    return (value(a) <= value(b) ? 0 : 0x80000000u) | (value(a) >= -value(b) ? 0 : 0x40000000u);
}

int main()
{
    const uint32_t special[] = { 0, 0x80000000, 1, 0x80000001, 0x007FFFFF, 0x807FFFFF, 0x00800000, 0x80800000, 0x3F000000,
                                 0x3F800000, 0xBF800000, 0x3F800001, 0x40000000, 0xC0000000, 0x7F7FFFFF, 0xFF7FFFFF,
                                 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000 };
    const int n = int(sizeof special / sizeof *special);
    int checked = 0;
    for (int i = 0; i < n * n; i++)
    {
        PPCVRegister a{}, b{}, d{};
        PPCCRRegister cr6{};
        cr6.lt = cr6.gt = 1;
        bool inside = true;
        for (int w = 0; w < 4; w++)
        {
            a.u32[w] = special[(i + w * 7) % n];
            b.u32[w] = special[(i / n + w * 3) % n];
            inside &= Wanted(a.u32[w], b.u32[w]) == 0;
        }
        const PPCVRegister given = a;
        PpcVcmpbfpRc(d, a, b, cr6);
        PpcVcmpbfpRc(a, a, b, cr6);                      // in place
        for (int w = 0; w < 4; w++, checked++)
            if (d.u32[w] != Wanted(given.u32[w], b.u32[w]) || a.u32[w] != d.u32[w])
                return std::printf("%08X against %08X: %08X\n", given.u32[w], b.u32[w], d.u32[w]), 1;
        if (bool(cr6.eq) != inside || cr6.lt || cr6.gt) return std::puts("cr6"), 1;
    }
    std::printf("vcmpbfp: %d words ok\n", checked);
}
