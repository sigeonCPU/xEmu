BITS 16
CPU 8086

mov ax, 0x2000
mov ds, ax

mov ax, 0x3000
mov es, ax

mov ax, 0x4000
mov ss, ax
mov sp, 0xFFFE

mov bx, 0x0010
mov word [bx], 0x1234
mov cx, [bx]

mov bp, 0x0020
mov word [bp], 0xABCD
mov dx, [bp]

mov si, ds
mov di, cs

mov [0x0030], es
mov es, [0x0030]

hlt
