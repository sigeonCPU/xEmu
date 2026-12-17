BITS 16
CPU 8086

; Configure data and stack segments
mov ax, 0x2000
mov ds, ax
mov ax, 0x4000
mov ss, ax
mov ax, 0x3000
mov es, ax
mov sp, 0xFFFE

; Configure address registers
mov bx, 0x0100
mov si, 0x0020
mov di, 0x0040
mov bp, 0x0200

; Register and memory operands
mov ax, 0x1234
mov [bx + si], ax
mov cx, [bx + si]

; Signed displacement
mov byte [bx - 1], 0xAB
mov dl, [bx - 1]

; BP-based addressing uses SS
mov word [bp + di + 0x10], 0x5678
mov dx, [bp + di + 0x10]

; Direct memory addressing
mov word [0x0300], 0x9ABC
mov ax, [0x0300]
mov [0x0302], ax

; Byte register aliases
mov ah, 0xEF
mov [0x0304], al
mov [0x0305], ah

; Segment registers
mov [0x0310], ds
mov [0x0312], ss
mov [0x0314], cs
mov [0x0316], es
mov es, [0x0310]

; Register-to-register transfer
mov cx, ax
nop
hlt
