    .set noreorder
    .set noat
    .text
    .globl dnd_wait_hook

/* displayJogDNDResult completa il comando prima di disegnare la schermata. */
#ifdef SMT_I5220S
#define SYSTEM_GOT -0x325c
#define STATUS_GOT -0x7a88
#define SEND_DND_GOT -0x39fc
#define WAIT_DND_GOT -0x4ba4
#elif defined(SMT_I5230)
#define SYSTEM_GOT -0x380c
#define STATUS_GOT -0x7ae0
#define SEND_DND_GOT -0x3f28
#define WAIT_DND_GOT -0x4f54
#else
#define SYSTEM_GOT -0x3840
#define STATUS_GOT -0x7ae4
#define SEND_DND_GOT -0x3f64
#define WAIT_DND_GOT -0x4f94
#endif

dnd_wait_hook:
    addiu   $sp, $sp, -32
    sw      $ra, 28($sp)
    sw      $gp, 24($sp)
    lui     $a0, %hi(dnd_on)
    addiu   $a0, $a0, %lo(dnd_on)
    lw      $t9, SYSTEM_GOT($gp)
    jalr    $t9
    nop
    lw      $gp, 24($sp)
    ori     $t0, $zero, 0x600
    beq     $v0, $t0, stock
    nop

    /* Gli stessi valori impostati dal parser Samsung, che qui non è in attesa. */
    sltu    $t0, $zero, $v0
    addiu   $t0, $t0, 1                /* 1 = completato, 2 = fallito */
    lw      $t1, STATUS_GOT($gp)        /* cm_msg_stat */
    sw      $t0, 0($t1)
    b       done
    nop

stock:
    addiu   $a0, $zero, -1
    lui     $a1, %hi(enable)
    addiu   $a1, $a1, %lo(enable)
    lui     $a2, %hi(jog)
    addiu   $a2, $a2, %lo(jog)
    lw      $t9, SEND_DND_GOT($gp)      /* sendUI2CMSettingDND */
    jalr    $t9
    nop
    lw      $gp, 24($sp)
    lw      $t9, WAIT_DND_GOT($gp)      /* cm_jog_msg_waiting */
    jalr    $t9
    nop

done:
    lw      $gp, 24($sp)
    lw      $ra, 28($sp)
    jr      $ra
    addiu   $sp, $sp, 32

dnd_on: .asciz "/usr/share/smt-feature/smt-feature '*78'"
enable: .asciz "ENABLE"
jog:    .asciz "JOG"
