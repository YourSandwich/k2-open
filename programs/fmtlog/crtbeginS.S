/* GCC 8.3.0's libgcc/crtstuff.c for a shared library, as ARM code (Debian's is Thumb): it calls the hooks for transactional
 * memory and ends what the library registered. Copyright (C) 1991-2018 Free Software Foundation, Inc.
 * GPL-3.0-or-later with the GCC Runtime Library Exception 3.1. */
	.syntax unified
	.arch armv7-a
	.arm
	.weak _ITM_deregisterTMCloneTable
	.weak _ITM_registerTMCloneTable
	.weak __cxa_finalize
	.hidden __TMC_END__

/* The distance from an "add rd, pc" to a place, and from a "ldr rd, [pc, rd]". */
	.macro away place, from
	.word \place - (\from + 8)
	.endm

	.section .tm_clone_table, "aw", %progbits
	.align 2
clones:

	.data
	.align 2
	.globl __dso_handle
	.hidden __dso_handle
	.type __dso_handle, %object
__dso_handle:
	.long __dso_handle

	.bss
	.type completed, %object
	.size completed, 1
completed:
	.zero 1

	.text
	.align 2
	.type deregister_tm_clones, %function
deregister_tm_clones:
	ldr r0, .Lclones_d
	ldr r3, .Lend_d
.Ld0:	add r0, pc, r0
	ldr r2, .Lgot_d
.Ld1:	add r3, pc, r3
	cmp r3, r0
.Ld2:	add r2, pc, r2
	bxeq lr
	ldr r3, .Lhook_d
	sub sp, sp, #8
	ldr r3, [r2, r3]
	str r3, [sp, #4]
	cmp r3, #0
	beq .Lnone_d
	add sp, sp, #8
	bx r3
.Lnone_d:
	add sp, sp, #8
	bx lr
.Lclones_d:	away clones, .Ld0
.Lend_d:	away __TMC_END__, .Ld1
.Lgot_d:	away _GLOBAL_OFFSET_TABLE_, .Ld2
.Lhook_d:	.word _ITM_deregisterTMCloneTable(GOT)

	.type register_tm_clones, %function
register_tm_clones:
	ldr r0, .Lclones_r
	ldr r3, .Lend_r
.Lr0:	add r0, pc, r0
.Lr1:	add r3, pc, r3
	sub r1, r3, r0
	ldr r2, .Lgot_r
	asr r1, r1, #2
.Lr2:	add r2, pc, r2
	add r1, r1, r1, lsr #31
	asrs r1, r1, #1
	bxeq lr
	ldr r3, .Lhook_r
	sub sp, sp, #8
	ldr r3, [r2, r3]
	str r3, [sp, #4]
	cmp r3, #0
	beq .Lnone_r
	add sp, sp, #8
	bx r3
.Lnone_r:
	add sp, sp, #8
	bx lr
.Lclones_r:	away clones, .Lr0
.Lend_r:	away __TMC_END__, .Lr1
.Lgot_r:	away _GLOBAL_OFFSET_TABLE_, .Lr2
.Lhook_r:	.word _ITM_registerTMCloneTable(GOT)

	.type at_exit, %function
at_exit:
	ldr r2, .Ldone_1
	ldr r3, .Lgot_e
.Le0:	add r2, pc, r2
.Le1:	add r3, pc, r3
	ldrb r2, [r2]
	cmp r2, #0
	bxne lr
	ldr r2, .Lfinalize
	push {r4, lr}
	ldr r3, [r3, r2]
	cmp r3, #0
	beq .Lno_finalize
	ldr r3, .Lhandle
.Le2:	ldr r0, [pc, r3]
	bl __cxa_finalize(PLT)
.Lno_finalize:
	bl deregister_tm_clones
	ldr r3, .Ldone_2
	mov r2, #1
.Le3:	add r3, pc, r3
	strb r2, [r3]
	pop {r4, pc}
.Ldone_1:	away completed, .Le0
.Lgot_e:	away _GLOBAL_OFFSET_TABLE_, .Le1
.Lfinalize:	.word __cxa_finalize(GOT)
.Lhandle:	away __dso_handle, .Le2
.Ldone_2:	away completed, .Le3

	.type at_start, %function
at_start:
	b register_tm_clones

	.section .init_array, "aw", %init_array
	.align 2
	.long at_start

	.section .fini_array, "aw", %fini_array
	.align 2
	.long at_exit

	.section .note.GNU-stack, "", %progbits
