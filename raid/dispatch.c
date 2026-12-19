// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrea Mazzoleni

#include "internal.h"

/**
 * General-register-only kernels cannot declare SIMD clobbers. Use a normal
 * function frame so the compiler handles saves, alignment and unwind data.
 * The clobbers list the SIMD registers used by the kernels that a calling
 * convention may require to preserve, without assuming a specific one:
 * the compiler saves only those that the target ABI actually requires,
 * like xmm6-xmm15 on Win64, the low 64 bits of v8-v15 on AAPCS64 and
 * d8-d15 on AAPCS32. Where all of them are caller-saved, like on SysV
 * x86-64 and the common 32-bit x86 conventions, the clobbers cost nothing.
 * On x86-64, xmm0-xmm5 are caller-saved in all the conventions.
 */
static __always_inline void raid_simd_clobber(void)
{
#ifdef CONFIG_X86_64
	asm volatile ("" : : : "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14", "xmm15");
#elif defined(CONFIG_X86_32) && defined(__SSE2__)
	asm volatile ("" : : : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
#elif defined(CONFIG_NEON)
	asm volatile ("" : : : "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15");
#elif defined(CONFIG_NEON32)
	asm volatile ("" : : : "d8", "d9", "d10", "d11", "d12", "d13", "d14", "d15");
#endif
}

/**
 * Keep the call opaque even under LTO. Inlining a kernel into a normal
 * function could let the compiler reuse its fixed SIMD registers.
 * The clobbers apply only at their own instructions, so keep these wrappers
 * free of any work or values needed after the call. The trailing clobber
 * also prevents a tail call from bypassing the restores.
 */
#if !defined(CONFIG_X86) && !defined(CONFIG_NEON) && !defined(CONFIG_NEON32)
#define RAID_DISPATCH
#elif defined(__clang__)
#define RAID_DISPATCH __attribute__((noinline, optnone))
#else
#define RAID_DISPATCH __attribute__((noipa))
#endif

RAID_DISPATCH void raid_gen_call(raid_gen_fn *fn, int nd, size_t size, void **v, int streaming)
{
	raid_simd_clobber();
	fn(nd, size, v, streaming);
	raid_simd_clobber();
}

RAID_DISPATCH void raid_rec_call(raid_rec_fn *fn, int nr, int *id, int *ip, int nd, size_t size, void **v)
{
	raid_simd_clobber();
	fn(nr, id, ip, nd, size, v);
	raid_simd_clobber();
}
