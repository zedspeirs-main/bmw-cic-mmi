/* QNX SH4 process entry: argc, argv[], NULL, envp[], NULL, auxv.
 * Entry layout matches the actual CIC CICAALIVE.BIN disassembly.
 * No global constructors. _init_libc precedes main; _exit avoids the
 * teardown fault observed in the field smoke test. */
.text
.align 2
.global _start
.type _start,@function
_start:
    mov.l .Lfpscr,r0
    lds r0,fpscr
    mov.l @r15,r8
    mov r15,r9
    add #4,r9
    mov r8,r10
    shll2 r10
    add r9,r10
    add #4,r10
    mov r10,r7
1:
    mov.l @r7+,r0
    tst r0,r0
    bf 1b
    mov r8,r4
    mov r9,r5
    mov r10,r6
    mov.l .Linit,r1
    jsr @r1
    nop
    mov r8,r4
    mov r9,r5
    mov r10,r6
    mov.l .Lmain,r1
    jsr @r1
    nop
    mov r0,r4
    mov.l .Lexit,r1
    jsr @r1
    nop
    trapa #0
.align 2
.Lfpscr: .long 0xc0000
.Linit: .long _init_libc
.Lmain: .long main
.Lexit: .long _exit
.size _start,.-_start
.section .note.GNU-stack,"",@progbits
