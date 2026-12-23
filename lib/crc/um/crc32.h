/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * CRC32 for User-Mode Linux on an arm64 host, with the host CPU's CRC32
 * instructions.
 *
 * The kernel runs natively on the host, and every supported host is Armv8.1 or
 * later, which makes FEAT_CRC32 mandatory, as it does the LSE atomics that
 * asm/lse.h already uses unconditionally.  Nothing is probed.  Each inline
 * assembly names the extension it needs, whatever the compiler's default.
 * arm64 Linux's ../arm64/crc32-core.S is not built here: asm/assembler.h does
 * not assemble for UML, and its four-way PMULL routines would need
 * kernel-mode NEON, which UML has not.
 */

#include <linux/unaligned.h>

#define UML_CRC32_ASM	".arch_extension crc\n"

/*
 * The least-significant-bit-first CRC of one polynomial: c is "" for CRC32 and
 * "c" for CRC32C.
 */
#define DEFINE_UML_CRC32_LE(name, c)					\
static inline u32 name(u32 crc, const u8 *p, size_t len)		\
{									\
	for (; len >= 8; p += 8, len -= 8)				\
		asm(UML_CRC32_ASM "crc32" c "x %w0, %w0, %x1"		\
		    : "+r" (crc) : "r" (get_unaligned_le64(p)));	\
	if (len & 4) {							\
		asm(UML_CRC32_ASM "crc32" c "w %w0, %w0, %w1"		\
		    : "+r" (crc) : "r" (get_unaligned_le32(p)));	\
		p += 4;							\
	}								\
	if (len & 2) {							\
		asm(UML_CRC32_ASM "crc32" c "h %w0, %w0, %w1"		\
		    : "+r" (crc) : "r" ((u32)get_unaligned_le16(p)));	\
		p += 2;							\
	}								\
	if (len & 1)							\
		asm(UML_CRC32_ASM "crc32" c "b %w0, %w0, %w1"		\
		    : "+r" (crc) : "r" ((u32)*p));			\
	return crc;							\
}

DEFINE_UML_CRC32_LE(crc32_le_arch, "")
DEFINE_UML_CRC32_LE(crc32c_arch, "c")

/*
 * The most-significant-bit-first CRC32 is the other one with the bits of the
 * CRC, and of each byte of the data, reversed.
 */
static inline u32 crc32_be_arch(u32 crc, const u8 *p, size_t len)
{
	asm("rbit %w0, %w0" : "+r" (crc));
	for (; len >= 8; p += 8, len -= 8) {
		u64 data = get_unaligned_le64(p);

		asm(UML_CRC32_ASM
		    "rbit %x1, %x1\n"
		    "rev %x1, %x1\n"
		    "crc32x %w0, %w0, %x1"
		    : "+r" (crc), "+r" (data));
	}
	for (; len; p++, len--) {
		u32 data = *p;

		asm(UML_CRC32_ASM
		    "rbit %w1, %w1\n"
		    "lsr %w1, %w1, #24\n"
		    "crc32b %w0, %w0, %w1"
		    : "+r" (crc), "+r" (data));
	}
	asm("rbit %w0, %w0" : "+r" (crc));
	return crc;
}

static inline u32 crc32_optimizations_arch(void)
{
	return CRC32_LE_OPTIMIZATION |
	       CRC32_BE_OPTIMIZATION |
	       CRC32C_OPTIMIZATION;
}
