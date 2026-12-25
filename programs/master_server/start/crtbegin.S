/* GCC 8.3.0's libgcc/crtstuff.c as ARM code, as far as it does something here: at the start and the end it calls the hooks for
 * transactional memory, which this program does not have. Copyright (C) 1991-2018 Free Software Foundation, Inc.
 * GPL-3.0-or-later with the GCC Runtime Library Exception 3.1. */
	.syntax unified
	.arch armv7-a
	.arm
	.weak _ITM_deregisterTMCloneTable
	.weak _ITM_registerTMCloneTable
	.hidden __TMC_END__

	.section .tm_clone_table, "aw", %progbits
	.align 2
clones:

	.data
	.align 2
	.globl __dso_handle
	.hidden __dso_handle
	.type __dso_handle, %object
__dso_handle:
	.long 0

	.bss
	.type completed, %object
	.size completed, 1
completed:
	.zero 1

	.text
	.align 2
	.type deregister_tm_clones, %function
deregister_tm_clones:
	ldr r0, =clones
	ldr r3, =__TMC_END__
	cmp r3, r0
	bxeq lr
	ldr r3, =_ITM_deregisterTMCloneTable
	cmp r3, #0
	bxeq lr
	bx r3
	.pool

	.type register_tm_clones, %function
register_tm_clones:
	ldr r0, =clones
	ldr r1, =__TMC_END__
	sub r1, r1, r0
	asr r1, r1, #2
	add r1, r1, r1, lsr #31
	asrs r1, r1, #1
	bxeq lr
	ldr r3, =_ITM_registerTMCloneTable
	cmp r3, #0
	bxeq lr
	bx r3
	.pool

	.type at_exit, %function
at_exit:
	push {r4, lr}
	ldr r4, =completed
	ldrb r3, [r4]
	cmp r3, #0
	popne {r4, pc}
	bl deregister_tm_clones
	mov r3, #1
	strb r3, [r4]
	pop {r4, pc}
	.pool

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
