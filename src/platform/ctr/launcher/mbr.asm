; Master boot record for hard disk images made by the launcher.
; Loads the first sector of the active partition and starts it, like the
; MS-DOS MBR: DL = 80h, DS:SI = the partition entry.
; nasm -f bin -o mbr.bin mbr.asm   (then run make_boot_h.py)
bits 16
org 0x0600
start:
	cli
	xor ax, ax
	mov ss, ax
	mov sp, 0x7C00
	mov ds, ax
	mov es, ax
	sti
	cld
	mov si, 0x7C00          ; move out of the way of the partition's boot sector
	mov di, 0x0600
	mov cx, 256
	rep movsw
	jmp 0:relocated
relocated:
	mov bp, 0x07BE          ; partition table
	mov cx, 4
.find:
	cmp byte [bp], 0x80
	je .found
	add bp, 16
	loop .find
	mov si, msg_noactive
	jmp fail
.found:
	mov di, 5               ; tries
.read:
	mov dx, [bp]            ; DL = 80h, DH = start head
	mov cx, [bp+2]          ; start cylinder and sector
	mov bx, 0x7C00
	mov ax, 0x0201
	int 0x13
	jnc .loaded
	xor ax, ax              ; reset the disk and try again
	mov dl, 0x80
	int 0x13
	dec di
	jnz .read
	mov si, msg_readerr
	jmp fail
.loaded:
	mov si, msg_noos
	cmp word [0x7DFE], 0xAA55
	jne fail
	mov si, bp
	mov dl, 0x80
	jmp 0:0x7C00
fail:
	lodsb
	or al, al
	jz .halt
	mov ah, 0x0E
	mov bx, 7
	int 0x10
	jmp fail
.halt:
	hlt
	jmp .halt
msg_noactive: db "No bootable partition", 0
msg_readerr:  db "Disk read error", 0
msg_noos:     db "Missing operating system", 0
	times 446-($-$$) db 0
