/* Checked on the meter: with a host sending during a restart, a received byte
 * overwrote a variable of ours in 12 of 12 restarts without this, in none of
 * 12 with it. What an overwritten pointer does: checked in emulation only.
 *
 * Reset_Handler: interrupts off from the first instruction.
 *
 * OWON's bootloader jumps here with interrupts enabled, VTOR still on its
 * own table (0x08000000), and its USART0 receive interrupt live (CTL0 RBNEIE,
 * NVIC IRQ 37). Until hal_early_init() points VTOR at our table, a byte that
 * arrives on the serial port runs the BOOTLOADER's receive handler
 * (0x0800110C). That handler keeps its state in RAM that is now ours: it
 * reads its state from 0x2000001C and writes the byte to 0x20000029, and,
 * depending on that state byte, to 0x2000002A-0x20000031, 0x20000020, or
 * into 0x20001000 onward with a counter at 0x20003800. Whatever our link puts
 * at those addresses is overwritten after .data and .bss were set up. One
 * build had the AFE bus's half-bit delay at 0x20000028: a host polling
 * through power-on left it at ~64 ms instead of 4 us, and every HY3131
 * transfer took seconds.
 *
 * This replaces the framework's (weak) Reset_Handler with the same start-up
 * behind a cpsid. Nothing before hal_early_init() needs an interrupt;
 * hal_early_init() moves VTOR and then enables them. */

    .syntax unified
    .cpu cortex-m4
    .thumb

    .section .text.Reset_Handler,"ax",%progbits
    .global Reset_Handler
    .type   Reset_Handler, %function
    .thumb_func
Reset_Handler:
    cpsid   i                           /* first: see above */
    movs    r1, #0
    b       2f
1:  ldr     r3, =_sidata
    ldr     r3, [r3, r1]
    str     r3, [r0, r1]
    adds    r1, r1, #4
2:  ldr     r0, =_sdata
    ldr     r3, =_edata
    adds    r2, r0, r1
    cmp     r2, r3
    bcc     1b
    ldr     r2, =_sbss
    b       4f
3:  movs    r3, #0
    str     r3, [r2]
    adds    r2, r2, #4
4:  ldr     r3, =_ebss
    cmp     r2, r3
    bcc     3b
    bl      SystemInit
    bl      __libc_init_array
    bl      main
    bx      lr
    .size   Reset_Handler, . - Reset_Handler
