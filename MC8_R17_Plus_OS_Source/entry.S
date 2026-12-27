.section .text.entry,"ax"
.code32
.global offline_entry
offline_entry:
 cli
 cld
 mov $0x80000000,%eax
 cpuid
 cmp $0x80000001,%eax
 jb bad_cpu
 mov $0x80000001,%eax
 cpuid
 test $0x20000000,%edx
 jz bad_cpu
 # BIOS entry arrives in 32-bit protected mode with paging off.
 mov $0x600000,%edi
 mov $3072,%ecx
 xor %eax,%eax
 rep stosl
 movl $0x601003,0x600000
 movl $0x602003,0x601000
 mov $0x602000,%edi
 mov $0x83,%eax
 mov $512,%ecx
1: mov %eax,(%edi)
 add $0x200000,%eax
 add $8,%edi
 loop 1b
 lgdt early_ptr
 mov %cr4,%eax
 or $0x620,%eax
 mov %eax,%cr4
 mov $0x600000,%eax
 mov %eax,%cr3
 mov $0xc0000080,%ecx
 rdmsr
 or $0x100,%eax
 wrmsr
 mov %cr0,%eax
 or $0x80010000,%eax
 mov %eax,%cr0
 ljmp $8,$bios64
bad_cpu:
 mov $0x3f8,%dx
 mov $'6',%al
 out %al,%dx
 mov $'4',%al
 out %al,%dx
1: hlt
 jmp 1b
.align 8
early_gdt:
 .quad 0,0x00af9b000000ffff,0x00cf93000000ffff
early_ptr:
 .word 23
 .quad early_gdt
.code64
bios64:
 xor %edi,%edi
 jmp common64

.org 0x100
.global efi_entry64
efi_entry64:
 cli
 cld
 mov $1,%edi
 mov $0x800000,%rsp
 lgdt early_ptr(%rip)
 pushq $8
 lea common64(%rip),%rax
 push %rax
 lretq
common64:
 mov $0x800000,%rsp
 mov $16,%ax
 mov %ax,%ss
 mov %ax,%ds
 mov %ax,%es
 xor %eax,%eax
 mov %ax,%fs
 mov %ax,%gs
 mov %cr0,%rax
 and $-13,%rax
 or $0x10022,%rax
 mov %rax,%cr0
 mov %cr4,%rax
 # Drop firmware global translations and disable user FS/GS base writes.
 and $-65665,%rax
 or $0x620,%rax
 mov %rax,%cr4
 fninit
 ldmxcsr initial_mxcsr(%rip)
 test %edi,%edi
 jnz 3f
 mov $0x900,%edi
 movzwl 0x8f0,%esi
 lea __bss_end(%rip),%rdx
 call bios_covers
 test %eax,%eax
 jnz 2f
 mov $0x3f8,%dx
 mov $'M',%al
 out %al,%dx
1: hlt
 jmp 1b
2: xor %edi,%edi
3: mov %edi,%edx
 lea __bss_start(%rip),%rdi
 lea __bss_end(%rip),%rcx
 sub %rdi,%rcx
 xor %eax,%eax
 rep stosb
 mov %edx,%edi
 call offline_main
1: cli
 hlt
 jmp 1b
.align 4
initial_mxcsr: .long 0x1f80

.text
.macro fault n
.global fault_\n
fault_\n:
 .if (\n!=8)&&(\n!=10)&&(\n!=11)&&(\n!=12)&&(\n!=13)&&(\n!=14)&&(\n!=17)&&(\n!=21)&&(\n!=29)&&(\n!=30)
 pushq $0
 .endif
 pushq $\n
 jmp trap_common
.pushsection .rodata
 .quad fault_\n
.popsection
.endm
.section .rodata
.balign 8
.global exception_stubs
exception_stubs:
.text
.irp vec,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
 fault \vec
.endr
.macro irq name,number
.global \name
\name:
 pushq $0
 pushq $\number
 jmp trap_common
.endm
irq irq0_entry,32
irq irq1_entry,33
irq irq4_entry,36
irq irq7_entry,39
irq irq12_entry,44
irq irq15_entry,47
irq user_syscall_trap,128

# Single frame for 64-bit kernel, AMD64 users and i386 compatibility users.
# The CPU supplies RIP CS RFLAGS RSP SS. Keep the pre-R3 ABI's low register
# order for the first eight general registers. Preserve SSE and x87 on IRQ.
trap_common:
 cld
 push %r15
 push %r14
 push %r13
 push %r12
 push %r11
 push %r10
 push %r9
 push %r8
 push %rax
 push %rcx
 push %rdx
 push %rbx
 pushq $0
 push %rbp
 push %rsi
 push %rdi
 xor %eax,%eax
 mov %gs,%ax
 push %rax
 mov %fs,%ax
 push %rax
 mov %es,%ax
 push %rax
 mov %ds,%ax
 push %rax
 mov $16,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %rsp,%r12
 and $-16,%rsp
 sub $512,%rsp
 fxsave64 (%rsp)
 fninit
 ldmxcsr initial_mxcsr(%rip)
 mov %r12,%rdi
 mov %cr2,%rsi
 call trap_handle
 test %eax,%eax
 jnz user_exit
 fxrstor64 (%rsp)
 mov %r12,%rsp
trap_return:
 pop %rax
 mov %ax,%ds
 pop %rax
 mov %ax,%es
 pop %rax
 mov %ax,%fs
 pop %rax
 mov %ax,%gs
 pop %rdi
 pop %rsi
 pop %rbp
 add $8,%rsp
 pop %rbx
 pop %rdx
 pop %rcx
 pop %rax
 pop %r8
 pop %r9
 pop %r10
 pop %r11
 pop %r12
 pop %r13
 pop %r14
 pop %r15
 add $16,%rsp
 iretq

.global user_enter
user_enter:
 push %rbp
 push %rbx
 push %r12
 push %r13
 push %r14
 push %r15
 mov %rsp,kernel_rsp(%rip)
 fxsave64 kernel_fx(%rip)
 mov %edi,%eax
 mov %rax,%cr3
 mov user_fpu(%rip),%rax
 fxrstor64 (%rax)
 sub $216,%rsp
 mov %rsp,%rdi
 mov user_frame(%rip),%rsi
 mov $27,%ecx
 rep movsq
 jmp trap_return
user_exit:
 # Preserve the interrupted image, not any scratch registers used by C.
 mov %rsp,%rsi
 mov user_fpu(%rip),%rdi
 mov $64,%ecx
 rep movsq
 mov pd(%rip),%rax
 mov %rax,%cr3
 mov kernel_rsp(%rip),%rsp
 fxrstor64 kernel_fx(%rip)
 xor %eax,%eax
 mov %ax,%fs
 mov %ax,%gs
 mov $16,%ax
 mov %ax,%ss
 pop %r15
 pop %r14
 pop %r13
 pop %r12
 pop %rbx
 pop %rbp
 ret

.bss
.balign 16
kernel_fx: .skip 512
kernel_rsp: .quad 0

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
