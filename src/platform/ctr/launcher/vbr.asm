; Boot sector for the empty FAT16 partition the launcher makes. The launcher
; fills in the BPB (bytes 3-61). Installing DOS or Windows (SYS, FORMAT /S or
; Windows Setup) replaces this code.
bits 16
org 0x7C00
	jmp short code
	nop
	times 0x3E-($-$$) db 0  ; BPB, filled in by the launcher
code:
	xor ax, ax
	mov ds, ax
	mov si, msg
.print:
	lodsb
	or al, al
	jz .halt
	mov ah, 0x0E
	mov bx, 7
	int 0x10
	jmp .print
.halt:
	hlt
	jmp .halt
msg: db "This disk has no operating system yet.", 13, 10
     db "Boot a startup floppy or the Windows 98 CD with it to install one.", 13, 10, 0
	times 510-($-$$) db 0
	dw 0xAA55
