.arm

.global _InvalidateAndFlushCaches

_ClearCacheKernel:
	cpsid aif
	mov r0, #0
	mcr p15, 0, r0, c7, c10, 0	@ Clean entire data cache
	mcr p15, 0, r0, c7, c10, 5	@ Data Memory Barrier
	mcr p15, 0, r0, c7, c5, 0	@ Invalidate entire instruction cache / Flush BTB
	mcr p15, 0, r0, c7, c10, 4	@ Data Sync Barrier
	bx lr

_InvalidateAndFlushCaches:
	ldr r0, =_ClearCacheKernel
	svc 0x80					@ svcCustomBackdoor
	bx lr

@ -----------------------------------------------------------------------------
@ void _FlushCodeRange(const void *addr, u32 len)
@
@ Makes freshly generated JIT code at [addr, addr+len) visible to the CPU:
@ writes the range back out of the data cache, then drops stale copies of it
@ from the instruction cache. This replaces _InvalidateAndFlushCaches() after
@ every compiled block, which cleaned the whole data cache and threw away the
@ whole instruction cache.
@
@ Runs through svcCustomBackdoor on this core only, like
@ _InvalidateAndFlushCaches. Don't use Luma3DS's svcFlushDataCacheRange (0x91)
@ and svcInvalidateInstructionCacheRange (0x93) here: they call kernel
@ routines that repeat the operation on the other CPU cores, where addr
@ belongs to another process or none. The kernel then crashes with a data
@ abort on core 1 or 2. The JIT's code only runs on the thread that writes
@ it, so this core is enough.
@ -----------------------------------------------------------------------------
.equ CACHE_LINE, 32				@ ARM11 MPCore L1 line size
.equ RANGE_LIMIT, 0x4000		@ above this, flushing everything is quicker

_FlushCodeRangeKernel:			@ r0 = addr, r1 = len (kernel mode)
	cpsid aif
	mov r3, #0
	cmp r1, #RANGE_LIMIT
	bhi 3f
	add r1, r0, r1				@ r1 = end
	bic r0, r0, #(CACHE_LINE - 1)
	mov r2, r0
1:	mcr p15, 0, r2, c7, c10, 1	@ Clean data cache line (MVA)
	add r2, r2, #CACHE_LINE
	cmp r2, r1
	blo 1b
	mcr p15, 0, r3, c7, c10, 4	@ Data Sync Barrier
2:	mcr p15, 0, r0, c7, c5, 1	@ Invalidate instruction cache line (MVA)
	add r0, r0, #CACHE_LINE
	cmp r0, r1
	blo 2b
	mcr p15, 0, r3, c7, c5, 6	@ Flush entire branch target cache
	b 4f
3:	mcr p15, 0, r3, c7, c10, 0	@ Clean entire data cache
	mcr p15, 0, r3, c7, c10, 4	@ Data Sync Barrier
	mcr p15, 0, r3, c7, c5, 0	@ Invalidate entire instruction cache / Flush BTB
4:	mcr p15, 0, r3, c7, c10, 4	@ Data Sync Barrier
	mcr p15, 0, r3, c7, c5, 4	@ Flush prefetch buffer
	bx lr

.global _FlushCodeRange
.type   _FlushCodeRange, %function
_FlushCodeRange:				@ r0 = addr, r1 = len
	cmp r1, #0
	bxeq lr
	mov r2, r1
	mov r1, r0
	ldr r0, =_FlushCodeRangeKernel
	svc 0x80					@ svcCustomBackdoor(func, r1, r2) -> func(r1, r2)
	bx lr
