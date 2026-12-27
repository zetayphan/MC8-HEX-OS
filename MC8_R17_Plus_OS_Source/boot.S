.code16
# Stage complete 512 KiB blocks below the EBDA. The last block has
# 1..256 sectors, including the exact-multiple case.
.if PAYLOAD_SECTORS < 1 || PAYLOAD_SECTORS > 2048
 .error "Kernel must fit in the 2..6 MiB image window"
.endif
.set FIRST, ((PAYLOAD_SECTORS - 1) / 256) * 256
.set LAST, PAYLOAD_SECTORS - FIRST
.set LOW_KIB, 576
.set DIRECT_START, 0x18000000
.macro read_cd count
 # Read kernel explicitly, one 2048-byte CD sector at a time.
 movw $\count,%cx
1:
 movw $1,dap+2-_start
 push %cx
 push %ds
 mov $dap-_start,%si
 mov drive-_start,%dl
 mov $0x4200,%ax
 int $0x13
 pop %ds
 pop %cx
 jc disk_fail
 addw $0x80,dap+6-_start
 addl $1,dap+8-_start
 loop 1b
.endm
.macro enable_pe
 cli
 in $0x92,%al
 and $0xfe,%al
 or $2,%al
 out %al,$0x92
 lgdt gdtptr-_start
 mov %cr0,%eax
 or $1,%eax
 mov %eax,%cr0
.endm
.global _start
_start:
 cli
 ljmp $0x0800,$(real-_start)
real:
 mov $0x0800,%ax
 mov %ax,%ds
 xor %ax,%ax
 mov %ax,%ss
 mov $0x7c00,%sp
 mov %ax,%es
 cld
 sti
 mov %dl,drive-_start
 # Both the bounce buffer and temporary stack must be below EBDA.
 int $0x12
 cmpw $LOW_KIB,%ax
 jb disk_fail
 # VBE mode 0x144 is not universal: use QEMU standard 0x118 or 0x140+; scan modes.
 xor %ax,%ax
 mov %ax,%es
 mov $0x500,%di
 mov $0x4f00,%ax
 movl $0x32454256,%es:(%di)
 int $0x10
 cmp $0x004f,%ax
 jne no_video
 mov %es:0x50e,%si
 mov %es:0x510,%ax
 mov %ax,%fs
scan:
 mov %fs:(%si),%cx
 add $2,%si
 cmp $0xffff,%cx
 je no_video
 push %si
 push %cx
 mov $0x700,%di
 mov $0x4f01,%ax
 int $0x10
 pop %cx
 pop %si
 cmp $0x004f,%ax
 jne scan
 cmpb $32,%es:0x719
 je check_size
 cmpb $24,%es:0x719
 je check_size
 cmpb $16,%es:0x719
 jne scan
check_size:
 cmpw $800,%es:0x712
 jb scan
 cmpw $1920,%es:0x712
 ja scan
 cmpw $1200,%es:0x714
 ja scan
 cmpw $600,%es:0x714
 jb scan
 testw $0x80,%es:0x700
 jz scan
 mov %cx,%bx
 or $0x4000,%bx
 mov $0x4f02,%ax
 int $0x10
 cmp $0x004f,%ax
 je memory_map
no_video:
 xor %ax,%ax
 mov %ax,%es
 movw $0,%es:0x712
memory_map:
 xor %ax,%ax
 mov %ax,%es
 # E820 records at 0x900, count at 0x8f0
 xor %ebx,%ebx
 mov $0x900,%di
 movw $0,%es:0x8f0
emap:
 mov $0xe820,%eax
 mov $0x534d4150,%edx
 mov $24,%ecx
 movl $1,%es:20(%di)
 int $0x15
 jc done
 cmp $0x534d4150,%eax
 jne memory_fail
 cmp $20,%ecx
 jb memory_fail
 incw %es:0x8f0
 add $24,%di
 test %ebx,%ebx
 jz done
 cmp $0x1500,%di
 jae memory_fail
 jmp emap
done:
 # Before writing above 1 MiB, establish full usable coverage up to
 # the dynamic allocator. Coalesce adjacent records in any order.
 cmpw $0,%es:0x8f0
 je memory_fail
 mov $0x100000,%ebx
cover:
 mov %ebx,%esi
 mov $0x900,%di
 movw %es:0x8f0,%cx
region:
 testl $1,%es:20(%di)
 jz region_next
 cmpl $0,%es:4(%di)
 jne region_next
 movl %es:0(%di),%eax
 cmp $DIRECT_START,%eax
 jae region_next
 cmpl $0,%es:12(%di)
 jne long_region
 movl %es:8(%di),%edx
 test %edx,%edx
 jz region_next
 add %eax,%edx
 jnc region_limit
long_region:
 mov $DIRECT_START,%edx
region_limit:
 cmpl $1,%es:16(%di)
 jne reserved
 cmp %ebx,%eax
 ja region_next
 cmp %esi,%edx
 jbe region_next
 mov %edx,%esi
 jmp region_next
reserved:
 cmp $0x100000,%edx
 ja memory_fail
region_next:
 add $24,%di
 loop region
 cmp %ebx,%esi
 jbe memory_fail
 mov %esi,%ebx
 cmp $DIRECT_START,%ebx
 jb cover
 jmp stage
memory_fail:
 mov $0x0e4d,%ax
 int $0x10
 jmp fail
stage:
 mov $0x0800,%ax
 mov %ax,%ds
 cld
 .if FIRST
 # A short 16-bit protected-mode code descriptor and flat data
 # descriptors allow a clean return to BIOS between 512 KiB copies.
repeat_block:
 read_cd 256
 enable_pe
 ljmp $24,$copy_block
copy_block:
 mov $16,%ax
 mov %ax,%ds
 mov %ax,%es
 cld
 mov $0x8800,%esi
 movl copy_dest,%edi
 mov $(256*512),%ecx
 addr32 rep movsl
 movl %edi,copy_dest
 mov $32,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %ax,%ss
 mov %cr0,%eax
 and $0xfffffffe,%eax
 mov %eax,%cr0
 ljmp $0x0800,$(resume_bios-_start)
resume_bios:
 xor %ax,%ax
 mov %ax,%es
 mov %ax,%ss
 mov $0x0800,%ax
 mov %ax,%ds
 movw $0x0880,dap+6-_start
 sti
 cmpl $(0x200000 + FIRST*2048),copy_dest-_start
 jb repeat_block
 .endif
 read_cd LAST
 enable_pe
 ljmpl $8,$protected
disk_fail:
 mov $0x0e44,%ax
 int $0x10
fail:
 mov $0x0e45,%ax
 int $0x10
 cli
1: hlt
 jmp 1b
.align 8
gdt: .quad 0,0x00cf9a000000ffff,0x00cf92000000ffff
 .if FIRST
 .quad 0x00009a000000ffff,0x000092000000ffff
 .endif
gdtptr: .word .-gdt-1
 .long gdt
copy_dest: .long 0x200000
drive: .byte 0
.align 4
dap: .byte 16,0
 .word 1,0,0x0880
 .quad 25
.code32
protected:
 mov $16,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %ax,%ss
 mov %ax,%fs
 mov %ax,%gs
 cld
 mov $0x100000,%edi
 xor %eax,%eax
 # Zero the scratch megabyte and unused payload tail. Preserve all
 # previously copied blocks, beginning at 2 MiB.
 mov $0x40000,%ecx
 rep stosl
 mov $(0x200000 + FIRST*2048),%edi
 mov $((2048-FIRST)*512),%ecx
 rep stosl
 mov $0x8800,%esi
 mov $(0x200000 + FIRST*2048),%edi
 mov $(LAST*512),%ecx
 rep movsl
 mov $0x90000,%esp
 mov %cr0,%eax
 and $0xfffffff3,%eax
 or $0x22,%eax
 mov %eax,%cr0
 fninit
 mov $0x200000,%eax
 call *%eax
1: hlt
 jmp 1b
