/* SH4 integer division for GCC's call-div1 ABI: r4/r5 -> r0.
 * Preserve all non-result general registers used, no FPU state or OS calls.
 * Shift/subtract division with carry detecting a 33-bit partial remainder. */
.text
.align 2
.global __sdivsi3
.hidden __sdivsi3
.type __sdivsi3,@function
__sdivsi3:
 mov.l r1,@-r15
 mov.l r2,@-r15
 mov.l r3,@-r15
 mov.l r6,@-r15
 mov.l r7,@-r15
 mov r4,r3
 mov r5,r6
 mov r4,r7
 xor r5,r7
 cmp/pz r3
 bt 1f
 neg r3,r3
1:
 cmp/pz r6
 bt .Ldivide
 neg r6,r6
 bra .Ldivide
 nop
.size __sdivsi3,.-__sdivsi3
.align 2
.global __udivsi3
.hidden __udivsi3
.type __udivsi3,@function
__udivsi3:
 mov.l r1,@-r15
 mov.l r2,@-r15
 mov.l r3,@-r15
 mov.l r6,@-r15
 mov.l r7,@-r15
 mov r4,r3
 mov r5,r6
 mov #0,r7
.Ldivide:
 mov #0,r0
 tst r6,r6
 bt .Lfinish
 mov #0,r1
 mov #32,r2
.Lloop:
 shll r0
 shll r3
 rotcl r1
 bt .Lsubtract
 cmp/hs r6,r1
 bf .Lnext
.Lsubtract:
 sub r6,r1
 add #1,r0
.Lnext:
 dt r2
 bf .Lloop
 cmp/pz r7
 bt .Lfinish
 neg r0,r0
.Lfinish:
 mov.l @r15+,r7
 mov.l @r15+,r6
 mov.l @r15+,r3
 mov.l @r15+,r2
 rts
 mov.l @r15+,r1
.size __udivsi3,.-__udivsi3
.section .note.GNU-stack,"",@progbits
