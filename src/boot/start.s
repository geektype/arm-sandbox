.section .text
.global _start


_start:
    // Ensure we're in ARM mode
    mrs r0, cpsr
    bic r0, r0, #0x1F    // Clear mode bits
    orr r0, r0, #0x13    // Set SVC mode
    msr cpsr, r0
    // Set stack pointer
    ldr r0, =stack_top
    mov sp, r0

    // Point VBAR at our exception vector table so the CPU knows where to
    // jump on an exception (default base is 0x0, which is not our code).
    ldr r0, =_vectors
    mcr p15, 0, r0, c12, c0, 0

    // Set up the IRQ mode's banked stack. Switch into IRQ mode (keeping
    // IRQ+FIQ masked, 0xD2), point its sp at irq_stack_top, then return to
    // SVC mode (0xD3). SVC's own sp is banked, so it survives the trip.
    msr cpsr_c, #0xD2
    ldr sp, =irq_stack_top
    msr cpsr_c, #0xD3

    ldr r0, =__bss_start
    ldr r1, =__bss_end
    mov r2, #0
    1: cmp r0, r1
       strlt r2, [r0], #4
       blt 1b


    bl main

_halt:
    b _halt
