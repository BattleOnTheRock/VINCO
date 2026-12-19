; fov_stub.asm - "Field of view (game camera)" for game build 1.0.2.1 (2026-12-19).
;
; The game stores each camera frame's vertical field of view with one instruction, vmovss [rcx+50h], xmm0, at
; image+0x053AFAC5 (5 bytes). The menu puts a 5-byte jump there; this stub keeps every register the game may hold
; (flags, rax rcx rdx r8-r11, xmm1-xmm5), asks vhFovFilter for the value to store, does the original store and jumps
; back behind it. Method as in VI-FirstPerson (erfet, MIT) and gta6-fov-wheel (MIT); our own code.

EXTERN vhFovFilter:PROC

.data
PUBLIC vhFovReturn
vhFovReturn QWORD 0                     ; image+0x053AFACA, set before the jump is written

.code
PUBLIC vhFovStub
vhFovStub PROC
    pushfq
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 192                        ; 32 shadow + 8 integer slots + 6 xmm slots
    mov [rsp+32], rax
    mov [rsp+40], rcx
    mov [rsp+48], rdx
    mov [rsp+56], r8
    mov [rsp+64], r9
    mov [rsp+72], r10
    mov [rsp+80], r11
    movdqu xmmword ptr [rsp+96], xmm1
    movdqu xmmword ptr [rsp+112], xmm2
    movdqu xmmword ptr [rsp+128], xmm3
    movdqu xmmword ptr [rsp+144], xmm4
    movdqu xmmword ptr [rsp+160], xmm5
    mov rdx, rcx                        ; float vhFovFilter(float fov, void* frame): fov stays in xmm0
    call vhFovFilter                    ; the new value comes back in xmm0
    movdqu xmm5, xmmword ptr [rsp+160]
    movdqu xmm4, xmmword ptr [rsp+144]
    movdqu xmm3, xmmword ptr [rsp+128]
    movdqu xmm2, xmmword ptr [rsp+112]
    movdqu xmm1, xmmword ptr [rsp+96]
    mov r11, [rsp+80]
    mov r10, [rsp+72]
    mov r9, [rsp+64]
    mov r8, [rsp+56]
    mov rdx, [rsp+48]
    mov rcx, [rsp+40]
    mov rax, [rsp+32]
    mov rsp, rbp
    pop rbp
    popfq
    vmovss dword ptr [rcx+50h], xmm0    ; the game's own store
    jmp qword ptr [vhFovReturn]
vhFovStub ENDP

END
