.nds
.thumb

.open "base/overlay/overlay_0129.bin", 0x023D3000
.orga 0xCF00
// Keep the resident scratch block at 0x023DFF60 and above clear.
.area 0x60, 0
.definelabel DreamBallItemId, 576

DreamBall_GetSpriteMember:
    // r1 selects tiles, palette, cells, or animation.
    ldr r2, =DreamBallItemId
    cmp r0, r2
    bne DreamBall_OriginalSprite
    lsl r1, r1, #2
    ldr r0, =DreamBall_SpriteMembers
    ldr r0, [r0, r1]
    bx lr

DreamBall_OriginalSprite:
    push {r4, lr}
    mov r4, r1
    bl 0x0223251C
    lsl r0, r0, #4
    lsl r1, r4, #2
    ldr r2, =0x022375BC
    add r0, r0, r2
    ldr r0, [r0, r1]
    pop {r4, pc}

DreamBall_GetCaptureBallId:
    // Keep the full item ID in the capture task's 32-bit graphics field.
    ldr r1, =DreamBallItemId
    cmp r0, r1
    beq DreamBall_ReturnCaptureBallId
    ldr r1, =0x0207809D // ItemToBallId, Thumb entry
    bx r1
DreamBall_ReturnCaptureBallId:
    bx lr

.pool
.align 4
DreamBall_SpriteMembers:
    .word 369, 370, 371, 372
.endarea
.close

.open "base/overlay/overlay_0012.bin", 0x022378C0
.org 0x0223EBC6 // ItemToBallId in BtlCmd_StartCatchMonTask
    bl DreamBall_GetCaptureBallId
.close

.open "base/overlay/overlay_0007.bin", 0x0221BE20
.org 0x02232658
    push {r4, lr}
    bl DreamBall_GetSpriteMember
    pop {r4, pc}
.close
