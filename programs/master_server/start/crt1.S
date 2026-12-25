/* glibc 2.29's sysdeps/arm/start.S, csu/abi-note.S and csu/init.c, the program's entry, as ARM code: Debian's package has it as
 * Thumb code, stock not. Copyright (C) 1995-2019 Free Software Foundation, Inc. LGPL-2.1-or-later, the first two with an
 * exception for linking. */
	.syntax unified
	.arch armv7-a
	.arm

	.section .note.ABI-tag, "a", %note
	.align 2
	.long 4, 16, 1
	.asciz "GNU"
	.long 0, 3, 2, 0 /* Linux 3.2.0 */

	.section .rodata.cst4, "aM", %progbits, 4
	.align 2
	.globl _IO_stdin_used
	.type _IO_stdin_used, %object
	.size _IO_stdin_used, 4
_IO_stdin_used:
	.long 0x20001

	.text
	.align 2
	.globl _start
	.type _start, %function
_start:
	.fnstart
	mov r11, #0
	mov lr, #0
	pop {r1}
	mov r2, sp
	push {r2}
	push {r0}
	ldr r12, =__libc_csu_fini
	push {r12}
	ldr r0, =main
	ldr r3, =__libc_csu_init
	bl __libc_start_main
	bl abort
	.pool
	.cantunwind
	.fnend

	.data
	.align 2
	.globl __data_start
	.weak data_start
__data_start:
data_start:
	.long 0

	.section .note.GNU-stack, "", %progbits
