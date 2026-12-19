// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrea Mazzoleni

#ifndef RAID_SIMD_H
#define RAID_SIMD_H

/**
 * Helpers of the SIMD kernels. Include it after RAID_SIMD_START: GCC
 * refuses to inline an always_inline function compiled for a different
 * target, and fails the build. For this reason the always_inline helpers
 * used by the kernels, gf.h included, are defined here, and the kernels
 * call __builtin_memcpy() in place of the glibc memcpy() of _FORTIFY_SOURCE.
 */
#if defined(CONFIG_X86) || defined(CONFIG_NEON) || defined(CONFIG_NEON32)
#ifdef __clang__
/*
 * Minimum versions that support the RAID_SIMD_TARGET string. An older Clang
 * only warns about an unsupported string and ignores the attribute, leaving
 * the kernels compiled without any register restriction. So a too old
 * version must stop the build.
 *
 * Apple Clang reports its own version in __clang_major__, based on an LLVM
 * release up to one version older: Apple Clang 13.0 is LLVM 12. Each
 * threshold also covers this case.
 *
 * x86: general-regs-only is supported from Clang 13. Use 14 to exclude
 * Apple Clang 13.0, at the cost of rejecting upstream Clang 13.
 * AArch64: nofp is supported from Clang 16. Apple Clang 16 is LLVM 17, so
 * this is already safe. It only rejects Apple Clang 15 (LLVM 16).
 * ARM32: no-neon,soft-float is supported from Clang 11. Apple Clang doesn't
 * target 32-bit ARM.
 */
#if defined(CONFIG_X86) && __clang_major__ < 14
#error x86 SIMD kernels require Clang 14 or later
#elif defined(CONFIG_NEON) && __clang_major__ < 16
#error AArch64 SIMD kernels require Clang 16 or later
#elif defined(CONFIG_NEON32) && __clang_major__ < 11
#error ARM32 NEON kernels require Clang 11 or later
#endif

/*
 * Clang's integrated assembler checks each block against the restricted
 * target. Enable NEON for the handwritten instructions alone.
 */
#ifdef CONFIG_NEON
#define raid_asm(...) asm volatile (".arch_extension simd\n" __VA_ARGS__)
#elif defined(CONFIG_NEON32)
#define raid_asm(...) asm volatile (".fpu neon\n" __VA_ARGS__)
#endif
#elif defined(__GNUC__)
/*
 * Minimum versions that support general-regs-only in the target pragma:
 * GCC 11 on x86, and GCC 9 on ARM, where AArch32 is the last to get it.
 * GCC rejects an unsupported target string, but an explicit check gives a
 * clearer message.
 */
#if defined(CONFIG_X86) && __GNUC__ < 11
#error x86 SIMD kernels require GCC 11 or later
#elif __GNUC__ < 9
#error ARM SIMD kernels require GCC 9 or later
#endif
#else
#error SIMD kernels require GCC or Clang
#endif

#ifndef raid_asm
#define raid_asm(...) asm volatile (__VA_ARGS__)
#endif
#endif

#include "gf.h"

/**
 * Align a pointer at the specified size.
 */
static __always_inline void * __align_ptr(void *ptr, uintptr_t size)
{
	uintptr_t offset = (uintptr_t)ptr;

	offset = (offset + size - 1U) & ~(size - 1U);

	return (void *)offset;
}

/**
 * Assembler blocks.
 */
#ifdef CONFIG_X86
static __always_inline void raid_sse_begin(void)
{
}

static __always_inline void raid_sse_end(int streaming)
{
	/*
	 * Non-temporal streaming stores, like MOVNTDQ, use a weak memory model.
	 * To ensure that other processors correctly observe data written with
	 * streaming stores, execute a store-store memory barrier. Cached stores
	 * maintain normal cache-coherent ordering and do not require sfence.
	 */
	if (streaming)
		asm volatile ("sfence" : : : "memory");
}

static __always_inline void raid_avx_begin(void)
{
	raid_sse_begin();
}

static __always_inline void raid_avx_end(int streaming)
{
	raid_sse_end(streaming);

	/*
	 * Clear the upper parts of the vector registers before returning.
	 * This avoids AVX-to-legacy-SSE transition penalties on processors
	 * where mixing AVX and legacy SSE instructions incurs a cost.
	 */
	asm volatile ("vzeroupper" : : : "memory");
}
#endif /* CONFIG_X86 */

#ifdef CONFIG_NEON
static __always_inline void raid_neon_begin(void)
{
}

static __always_inline void raid_neon_end(void)
{
	/*
	 * Compiler memory barrier to ensure memory operations are not
	 * reordered across the end of SIMD operations.
	 */
	asm volatile ("" : : : "memory");
}
#endif

#ifdef CONFIG_NEON32
static __always_inline void raid_neon32_begin(void)
{
}

static __always_inline void raid_neon32_end(void)
{
	/*
	 * Compiler memory barrier to ensure memory operations are not
	 * reordered across the end of SIMD operations.
	 */
	asm volatile ("" : : : "memory");
}
#endif

#endif
