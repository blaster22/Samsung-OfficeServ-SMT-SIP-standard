    .set noreorder
    .set noat
    .text
    .globl dnd_hook
    .globl forward_hook

/* I modelli qui elencati conservano lo stesso frame nelle routine DND e inoltro. */
#ifdef SMT_I5220S
#define SYSTEM_GOT -0x6aa0
#define SNPRINTF_GOT -0x77e8
#define DND_SUCCESS 0x4f1cd4
#define DND_FAILURE 0x4f1d8c
#define DND_STOCK 0x4f1ba8
#define FORWARD_SAVE 0x4f0f60
#define FORWARD_SUCCESS 0x4f0fc8
#define FORWARD_FAILURE 0x4f10d4
#define FORWARD_STOCK 0x4f05f8
#elif defined(SMT_I5230)
#define SYSTEM_GOT -0x6aa4
#define SNPRINTF_GOT -0x77ec
#define DND_SUCCESS 0x4f19cc
#define DND_FAILURE 0x4f1a84
#define DND_STOCK 0x4f18a0
#define FORWARD_SAVE 0x4f0c58
#define FORWARD_SUCCESS 0x4f0cc0
#define FORWARD_FAILURE 0x4f0dcc
#define FORWARD_STOCK 0x4f02f0
#else
#define SYSTEM_GOT -0x6aa0
#define SNPRINTF_GOT -0x77ec
#define DND_SUCCESS 0x4f1d3c
#define DND_FAILURE 0x4f1df4
#define DND_STOCK 0x4f1c10
#define FORWARD_SAVE 0x4f0fc8
#define FORWARD_SUCCESS 0x4f1030
#define FORWARD_FAILURE 0x4f113c
#define FORWARD_STOCK 0x4f0660
#endif

dnd_hook:
    lw      $t0, 0x38($fp)              /* 1 = abilita */
    lui     $a0, %hi(dnd_off)
    beqz    $t0, dnd_send
    addiu   $a0, $a0, %lo(dnd_off)
    lui     $a0, %hi(dnd_on)
    addiu   $a0, $a0, %lo(dnd_on)
dnd_send:
    lw      $t9, SYSTEM_GOT($gp)
    jalr    $t9
    nop
    lw      $gp, 0x20($fp)
    ori     $t0, $zero, 0x600          /* configurazione non compatibile, riprendi percorso Samsung */
    beq     $v0, $t0, dnd_stock
    nop
    bnez    $v0, dnd_fail
    nop
    j       DND_SUCCESS
    nop
dnd_fail:
    j       DND_FAILURE
    nop
dnd_stock:
    lw      $v0, 0x68($fp)
    lw      $v1, 0x210($v0)
    j       DND_STOCK
    nop

    .align 4
forward_hook:
    lw      $t0, 0x40($fp)              /* 8 = JOG */
    ori     $t1, $zero, 8
    bne     $t0, $t1, forward_stock
    nop
    lw      $t0, 0x3c($fp)              /* 1 = abilita */
    ori     $t1, $zero, 1
    beq     $t0, $t1, forward_number
    nop
    lui     $a0, %hi(forward_off)
    b       forward_send
    addiu   $a0, $a0, %lo(forward_off)

forward_number:
    lw      $t0, 0x34($fp)              /* Destinazione del menu */
    beqz    $t0, forward_fail
    nop
    move    $t1, $t0
    ori     $t2, $zero, 21
validate_digits:
    lbu     $t3, 0($t1)
    beqz    $t3, validated
    addiu   $t2, $t2, -1
    beqz    $t2, forward_fail
    addiu   $t3, $t3, -48
    sltiu   $t3, $t3, 10
    beqz    $t3, forward_fail
    addiu   $t1, $t1, 1
    b       validate_digits
    nop

validated:
    beq     $t0, $t1, forward_fail
    nop
    addiu   $sp, $sp, -128
    addiu   $a0, $sp, 16
    ori     $a1, $zero, 96
    lui     $a2, %hi(forward_format)
    addiu   $a2, $a2, %lo(forward_format)
    move    $a3, $t0
    lw      $t9, SNPRINTF_GOT($gp)
    jalr    $t9
    nop
    lw      $gp, 0x20($fp)
    addiu   $a0, $sp, 16
    lw      $t9, SYSTEM_GOT($gp)
    jalr    $t9
    nop
    b       forward_result
    addiu   $sp, $sp, 128

forward_send:
    lw      $t9, SYSTEM_GOT($gp)
    jalr    $t9
    nop
forward_result:
    lw      $gp, 0x20($fp)
    ori     $t0, $zero, 0x600
    beq     $v0, $t0, forward_stock
    nop
    bnez    $v0, forward_fail
    nop
#ifdef PERSIST_FORWARD
    j       FORWARD_SAVE               /* Registra Mode e DestNumber prima dell'ACK. */
#else
    j       FORWARD_SUCCESS
#endif
    nop
forward_fail:
    j       FORWARD_FAILURE
    nop
forward_stock:
    lw      $v1, 0x80($fp)
    lui     $v0, 1
    j       FORWARD_STOCK
    nop

dnd_on:         .asciz "/usr/share/smt-feature/smt-feature '*78'"
dnd_off:        .asciz "/usr/share/smt-feature/smt-feature '*79'"
forward_format: .asciz "/usr/share/smt-feature/smt-feature '*72%s'"
forward_off:    .asciz "/usr/share/smt-feature/smt-feature '*73'"
