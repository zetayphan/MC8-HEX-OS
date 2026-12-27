.section .rdata,"a"
.global payload,payload_end
payload:
.incbin "build/offline.bin"
payload_end:
.section .note.GNU-stack,"",@progbits
