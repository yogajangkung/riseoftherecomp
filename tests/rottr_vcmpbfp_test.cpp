// The recompiler's vcmpbfp. (patches/xenonrecomp-rottr.patch): the two lines it writes, checked for
// bounds, NaN and a negative bound. Needs ppc_rottr/ (tools/recomp_rottr.sh):
//   clang++ -std=c++20 -msse4.1 -Ippc_rottr -IXenonRecomp/thirdparty/simde tests/rottr_vcmpbfp_test.cpp
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "ppc_config.h"
#include "ppc_context.h"
static void run(PPCContext& ctx, const float (&a)[4], const float (&b)[4])
{
    std::memcpy(ctx.v58.f32, a, 16);
    std::memcpy(ctx.v60.f32, b, 16);
	simde_mm_store_si128((simde__m128i*)ctx.v57.u32, simde_mm_or_si128(simde_mm_andnot_si128(simde_mm_castps_si128(simde_mm_cmple_ps(simde_mm_load_ps(ctx.v58.f32), simde_mm_load_ps(ctx.v60.f32))), simde_mm_set1_epi32(INT32_MIN)), simde_mm_andnot_si128(simde_mm_castps_si128(simde_mm_cmpge_ps(simde_mm_load_ps(ctx.v58.f32), simde_mm_xor_ps(simde_mm_load_ps(ctx.v60.f32), simde_mm_set1_ps(-0.0f)))), simde_mm_set1_epi32(0x40000000))));
	ctx.cr6.lt = 0; ctx.cr6.gt = 0; ctx.cr6.so = 0; ctx.cr6.eq = simde_mm_movemask_epi8(simde_mm_cmpeq_epi32(simde_mm_load_si128((simde__m128i*)ctx.v57.u32), simde_mm_setzero_si128())) == 0xFFFF;
}
int main()
{
    PPCContext ctx{};
    const float one[4] = {1, 1, 1, 1};
    run(ctx, {0.5f, 2.0f, -2.0f, NAN}, one);
    assert(ctx.v57.u32[0] == 0 && ctx.v57.u32[1] == 0x80000000u && ctx.v57.u32[2] == 0x40000000u && ctx.v57.u32[3] == 0xC0000000u);
    assert(!ctx.cr6.eq && !ctx.cr6.lt && !ctx.cr6.gt);
    run(ctx, {0, 1, -1, 0.5f}, one);
    assert(ctx.cr6.eq && !ctx.cr6.lt && ctx.v57.u32[1] == 0 && ctx.v57.u32[2] == 0);
    run(ctx, {0, 0, 0, 0}, {-1, -1, -1, -1});
    assert(ctx.v57.u32[0] == 0xC0000000u && !ctx.cr6.eq && !ctx.cr6.lt);
    std::puts("vcmpbfp: ok");
}
