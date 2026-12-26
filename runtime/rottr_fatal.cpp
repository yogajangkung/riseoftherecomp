// The game's own fatal error (sub_825380D0: a format and its arguments) shows
// its message on a development kit alone and then loops on the spot for ever.
// The compiler drops such a loop, and what lies after it ran instead: the
// engine was started over and over until its memory was gone, and the log told
// of that. Here the message and who gave it are logged, and the game ends.
#ifdef ROTTR_TITLE
#include "ppc_config.h"
#include "ppc_context.h"
#include "log.h"
#include "title.h"
#include <cstdio>
#include <cstdlib>
#include <string>

#ifndef MW2_SPLIT_GAME
extern "C" PPC_FUNC(sub_822A4F10);
#endif
#define T_vsnprintf 822A4F10

extern "C" PPC_FUNC(sub_825380D0)
{
    // The arguments where the console's variadic call puts them, and the text below them.
    const uint32_t frame = ctx.r1.u32, text = frame - 2560, format = ctx.r3.u32, from = uint32_t(ctx.lr);
    const uint64_t arguments[] = { ctx.r4.u64, ctx.r5.u64, ctx.r6.u64, ctx.r7.u64, ctx.r8.u64, ctx.r9.u64, ctx.r10.u64 };
    for (uint32_t i = 0; i < 7; i++) PPC_STORE_U64(frame + 24 + i * 8, arguments[i]);
    PPCContext call = ctx;
    call.r1.u64 = frame - 4096;
    call.r3.u64 = text;
    call.r4.u64 = 2048;
    call.r5.u64 = format;
    call.r6.u64 = frame + 24;
    PPC_STORE_U8(text, 0);
    GUEST_FUNC(T_vsnprintf)(call, base);
    PPC_STORE_U8(text + 2047, 0);
    LOGE("the game gave up, from %08X: %s", from, reinterpret_cast<const char*>(base + text));
    // Who called whom: a frame's caller is stored just below the frame above it.
    std::string callers;
    for (uint32_t at = frame, depth = 0; depth < 24; depth++)
    {
        const uint32_t above = PPC_LOAD_U32(at);
        if (above <= at || above - at > 0x10000) break;
        char one[16];
        std::snprintf(one, sizeof(one), " %08X", uint32_t(PPC_LOAD_U32(above - 8)));
        callers += one;
        at = above;
    }
    LOGE("  called by%s", callers.c_str());
    std::abort();
}
#endif
