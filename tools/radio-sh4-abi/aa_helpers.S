/* SH GCC fixed-size copy helper. Source r5, destination r4, three aligned
 * words; preserve registers including r0. GCC uses only for nonoverlap. */
.text
.align 2
.global __movmemSI12_i4
.hidden __movmemSI12_i4
.type __movmemSI12_i4,@function
__movmemSI12_i4:
 mov.l r0,@-r15
 mov.l @r5,r0
 mov.l r0,@r4
 mov.l @(4,r5),r0
 mov.l r0,@(4,r4)
 mov.l @(8,r5),r0
 mov.l r0,@(8,r4)
 rts
 mov.l @r15+,r0
.size __movmemSI12_i4,.-__movmemSI12_i4
.align 2
.global __clzsi2
.hidden __clzsi2
.type __clzsi2,@function
__clzsi2:
 mov #0,r0
 tst r4,r4
 bt .Lclz_zero
 mov.l r4,@-r15
.Lclz_loop:
 cmp/pz r4
 bf .Lclz_done
 shll r4
 bra .Lclz_loop
 add #1,r0
.Lclz_done:
 rts
 mov.l @r15+,r4
.Lclz_zero:
 rts
 mov #32,r0
.size __clzsi2,.-__clzsi2
.align 2
.global __ctzsi2
.hidden __ctzsi2
.type __ctzsi2,@function
__ctzsi2:
 mov #0,r0
 tst r4,r4
 bt .Lctz_zero
 mov.l r4,@-r15
.Lctz_loop:
 shlr r4
 bt .Lctz_done
 bra .Lctz_loop
 add #1,r0
.Lctz_done:
 rts
 mov.l @r15+,r4
.Lctz_zero:
 rts
 mov #32,r0
.size __ctzsi2,.-__ctzsi2
.section .note.GNU-stack,"",@progbits
