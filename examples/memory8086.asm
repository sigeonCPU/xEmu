BITS 16
CPU 8086

mov ax, 0x1234
mov bx, 0x2000

mov [bx], ax
mov cx, [bx]
mov dx, cx

mov ah, 0xAB
mov [bx + 2], ah
mov al, [bx + 2]

hlt
