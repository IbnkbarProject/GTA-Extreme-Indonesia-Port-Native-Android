// Freestanding GtaIndProfile. Input ECX, result EAX for both PE32 and PE32+.
.text
#ifdef __i386__
.def @feat.00; .scl 3; .type 0; .endef
.set @feat.00, 1
.globl _GtaIndProfile
_GtaIndProfile:
#else
.globl GtaIndProfile
GtaIndProfile:
#endif
    movl $0x47494e44, %eax
    testl %ecx, %ecx
    je 1f
    movl $3, %eax
    cmpl $1, %ecx
    je 1f
    movl $0x00cf88, %eax
    cmpl $2, %ecx
    je 1f
    movl $0x459eff, %eax
    cmpl $3, %ecx
    je 1f
    movl $0xffc845, %eax
    cmpl $4, %ecx
    je 1f
    movl %ecx, %eax
    shll $3, %eax
    addl $1150, %eax
1:  ret
