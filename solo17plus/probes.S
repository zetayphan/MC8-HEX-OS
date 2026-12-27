.code32
# Position-independent test programs copied into user pages by process.c.
# No code here runs with kernel privileges.
.section .rodata
.global batch_probe,batch_end,yield_probe,yield_end,abi_probe,abi_end
batch_probe:
 fildl 0x40001004
1:
 fistl 0x40001008
 incl 0x40001000
 jmp 1b
batch_end:
yield_probe:
 fildl 0x40001004
 mov $8,%eax
 int $0x80
 mov %eax,0x4000100c
 fistpl 0x40001008
 mov $2,%eax
 mov $42,%ebx
 int $0x80
 ud2
yield_end:

abi_probe:
 mov $10,%eax               # Nonblocking keyboard poll
 int $0x80
 mov %eax,0x40001000
 mov $11,%eax               # Read up to four bytes starting at offset one
 mov $0x40001100,%ebx
 mov $0x40001020,%ecx
 mov $4,%edx
 mov $1,%esi
 int $0x80
 mov %eax,0x40001004
 mov $11,%eax               # An out-of-range request
 mov $4097,%edx
 int $0x80
 mov %eax,0x40001008
 mov $11,%eax               # Reject a kernel name pointer
 mov $1,%edx
 mov $0x200000,%ebx
 int $0x80
 mov %eax,0x4000100c
 fld1
 mov $9,%eax
 mov $2,%ebx
 int $0x80
 mov %eax,0x40001010
 fistpl 0x40001018
 mov $9,%eax
 mov $6001,%ebx
 int $0x80
 mov %eax,0x40001014
 mov $2,%eax
 mov $0x89abcdef,%ebx
 int $0x80
 ud2
abi_end:
.text
.section .note.GNU-stack,"",@progbits

# Self-contained ELF64 app. R12 tracks seconds across sleeps, syscalls
# and involuntary preemption. XMM6 is an independent state check.
.code64
.section .rodata.pulse,"a"
.global pulse_image,pulse_end
pulse_image:
 .byte 127,69,76,70,2,1,1,0
 .quad 0
 .short 2,62
 .long 1
 .quad 0x40000000,64,0
 .long 0
 .short 64,56,1,0,0,0
 .long 1,5
 .quad pulse_body-pulse_image,0x40000000,0x40000000
 .quad pulse_end-pulse_body,pulse_end-pulse_body,1
pulse_body:
 xor %r12d,%r12d
1:
 inc %r12d
 mov %r12d,%ebx
 movd %ebx,%xmm6
 mov $4,%eax
 int $0x80
 mov $10,%ebx
 mov $3,%eax
 int $0x80
 mov $100,%ebx
 mov $9,%eax
 int $0x80
 test %eax,%eax
 jnz 2f
 movd %xmm6,%ebx
 cmp %r12d,%ebx
 jne 2f
 cmp $120,%r12d
 jb 1b
 mov $2,%eax
 int $0x80
2:
 mov $255,%ebx
 mov $2,%eax
 int $0x80
 ud2
pulse_end:
