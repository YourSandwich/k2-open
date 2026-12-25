/* glibc 2.29's csu/elf-init.c, io/stat.c, io/fstat.c, io/lstat.c and, as PART 5 only, stdlib/atexit.c as ARM code: the start of the
 * C++ objects and the old names of stat, which glibc links into every program. Copyright (C) 1996-2019 Free Software Foundation, Inc.
 * LGPL-2.1-or-later with an exception for linking. PART takes one of the objects alone, as in glibc's archive. */
	.syntax unified
	.arch armv7-a
	.arm
	.equ STAT_VERSION, 3

	.text
	.align 2
#if !defined(PART) || PART == 1
	.globl __libc_csu_init
	.type __libc_csu_init, %function
__libc_csu_init:
	push {r4, r5, r6, r7, r8, r9, r10, lr}
	mov r9, #0
	ldr r4, first
	mov r6, r0
	ldr r5, last
	mov r7, r1
0:	add r4, pc, r4
	mov r8, r2
1:	add r5, pc, r5
	bl _init
	sub r5, r5, r4
	asr r5, r5, #2
2:	cmp r9, r5
	popeq {r4, r5, r6, r7, r8, r9, r10, pc}
	ldr r3, [r4], #4
	mov r2, r8
	mov r1, r7
	mov r0, r6
	add r9, r9, #1
	blx r3
	b 2b
first:
	.long __init_array_start - 0b - 8
last:
	.long __init_array_end - 1b - 8
	.size __libc_csu_init, . - __libc_csu_init

	.globl __libc_csu_fini
	.type __libc_csu_fini, %function
__libc_csu_fini:
	bx lr
	.size __libc_csu_fini, . - __libc_csu_fini
#endif

	.macro old_name name, function
	.globl \name
	.type \name, %function
\name:
	mov r2, r1
	mov r1, r0
	mov r0, #STAT_VERSION
	b \function
	.endm

#if !defined(PART) || PART == 2
	old_name stat, __xstat
#endif
#if !defined(PART) || PART == 3
	old_name fstat, __fxstat
#endif
#if !defined(PART) || PART == 4
	old_name lstat, __lxstat
#endif

#if defined(PART) && PART == 5
	.globl atexit
	.type atexit, %function
atexit:
	ldr r3, handle
	mov r1, #0
0:	ldr r2, [pc, r3]
	b __cxa_atexit
handle:
	.long __dso_handle - 0b - 8
	.size atexit, . - atexit
	.hidden __dso_handle
#endif

	.section .note.GNU-stack, "", %progbits
