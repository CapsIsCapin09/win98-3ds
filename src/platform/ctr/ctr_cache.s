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
@ from the instruction cache. Uses the kernel's own range-based cache routines
@ that Luma3DS exposes as custom SVCs (no access check is done for them):
@   svc 0x91 = svcFlushDataCacheRange(addr, len)
@   svc 0x93 = svcInvalidateInstructionCacheRange(addr, len)
@ This replaces _InvalidateAndFlushCaches() after every compiled block, which
@ cleaned the whole data cache and threw away the whole instruction cache.
@ -----------------------------------------------------------------------------
.global _FlushCodeRange
.type   _FlushCodeRange, %function
_FlushCodeRange:
	push {r0, r1, lr}
	svc 0x91					@ svcFlushDataCacheRange
	pop {r0, r1}
	svc 0x93					@ svcInvalidateInstructionCacheRange
	pop {pc}
