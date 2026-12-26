// The C++ runtime's call of a handler (sub_82CCF350) ends in `blrl`, for which
// the recompiler writes a trap. It is the title's only one, so the function is
// written here and the recompiler stays the one every title has
// (docs/ondevice-build.md).
#ifdef ROTTR_TITLE
#include "ppc_config.h"
#include "ppc_context.h"
#include "title.h"

#define T_CallHandler   82CCF350
#define T_NotifyHandler 82CBD870   // tells a debugger where control goes; before the call and after it

#ifndef MW2_SPLIT_GAME
extern "C" PPC_FUNC(sub_82CBD870);
#endif

// r3 the handler, r5 a code, r6 the frame the handler belongs to.
GUEST_HOOK(T_CallHandler)
{
    const uint64_t back = ctx.lr, code = ctx.r5.u64, belongs = ctx.r6.u64;
    const uint32_t above = ctx.r1.u32, frame = above - 96;
    PPC_STORE_U32(frame + 8, uint32_t(back));
    PPC_STORE_U32(frame, above);
    ctx.r1.u32 = frame;
    ctx.r7.u64 = back;
    ctx.lr = 0x82CCF370;
    GUEST_FUNC(T_NotifyHandler)(ctx, base);
    PPC_STORE_U32(frame + 4, uint32_t(belongs));
    const uint32_t handler = ctx.r3.u32;
    ctx.lr = 0x82CCF380;
    PPC_CALL_INDIRECT_FUNC(handler);
    ctx.r5.u64 = code;
    if (uint32_t(code) == 256) ctx.r5.s64 = 2;
    ctx.lr = 0x82CCF394;
    GUEST_FUNC(T_NotifyHandler)(ctx, base);
    ctx.r7.u64 = PPC_LOAD_U32(ctx.r1.u32 + 8);
    ctx.lr = ctx.r7.u64;
    ctx.r1.s64 += 96;
}
#endif
