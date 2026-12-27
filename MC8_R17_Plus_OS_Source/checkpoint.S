.section .rodata.vxi,"a"
.balign 16
.global vxi_weights
.type vxi_weights,@object
vxi_weights:
.incbin "build/weights.bin"
.size vxi_weights, .-vxi_weights
.section .note.GNU-stack,"",@progbits
