; Boot sector for the launcher test. Asks the BIOS for the drive geometry and
; writes a marker sector ("BOOTOK", boot drive, INT 13h AH=08 results) to
; cylinder 0, head 0, sector 2 of the boot drive, then prints it and halts.
; Assemble with -DDRIVE=0x80 (hard disk MBR) or -DDRIVE=0x00 (floppy).
; With -DVBR it starts with a jump over a FAT boot sector's BPB, so it can be
; put into a partition's boot sector (bytes 0-2 and 3Eh-1FDh) to test an MBR.
bits 16
org 0x7C00
%ifdef VBR
	jmp short start
	nop
	times 0x3E-($-$$) db 0
%endif
start:
	cli
	xor ax, ax
	mov ds, ax
	mov es, ax
	mov ss, ax
	mov sp, 0x7C00
	sti
	mov [buf+6], dl          ; drive number the BIOS booted us from
	mov ah, 0x08
	mov dl, DRIVE
	int 0x13
	mov [buf+7], cx          ; max cylinder/sector
	mov [buf+9], dx          ; max head / drive count
	mov ax, 0x0301           ; write 1 sector
	mov cx, 0x0002           ; cylinder 0, sector 2
	mov dh, 0
	mov dl, DRIVE
	mov bx, buf
	int 0x13
	mov si, msg
.print:
	lodsb
	or al, al
	jz .done
	mov ah, 0x0E
	int 0x10
	jmp .print
.done:
	jmp .done
msg: db "BOOTOK marker written", 13, 10, 0
buf: db "BOOTOK"
	times 512-($-buf) db 0   ; buf holds the 512 bytes written to sector 2
