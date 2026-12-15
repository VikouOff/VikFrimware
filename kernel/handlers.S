/* Exception entry points that must control registers exactly. */
  .syntax unified
  .cpu cortex-m7
  .fpu fpv5-d16
  .thumb

/* SVC: the userland stub put its arguments in r0-r3 (and s0-s15 for floats)
 * and expects the results back in the same registers. The number is the
 * immediate of the "svc" instruction. The kernel function is called with the
 * caller's r0-r3/d0-d7, then r0-r3/d0-d7 are written back into the frame. */
  .section .ramfunc.SVC_Handler,"ax",%progbits
  .global SVC_Handler
  .type SVC_Handler, %function
  .thumb_func
SVC_Handler:
  tst lr, #4
  ite eq
  mrseq r0, msp
  mrsne r0, psp
  push {r4, lr}
  mov r4, r0
  ldr r1, [r0, #24]          @ stacked pc
  ldrb r1, [r1, #-2]         @ immediate of "svc #n"
  cmp r1, #SVC_COUNT
  bhs 9f
  ldr r2, =svc_table
  ldr r12, [r2, r1, lsl #2]
  cmp r12, #0
  beq 9f
  tst lr, #0x10              @ EXC_RETURN[4] == 0: extended (FP) frame
  bne 1f
  add r2, r4, #32
  vldmia r2, {d0-d7}
1:
  ldmia r4, {r0-r3}
  blx r12
  stmia r4, {r0-r3}
  ldr r2, [sp, #4]           @ our EXC_RETURN
  tst r2, #0x10
  bne 9f
  add r2, r4, #32
  vstmia r2, {d0-d7}
9:
  pop {r4, pc}
  .size SVC_Handler, . - SVC_Handler

/* PendSV: switches the userland to/from a checkpoint (circuit breaker).
 * It has the lowest priority, so it only runs once every other handler,
 * including an SVC in progress, is done. The hardware frame of the userland
 * is on its process stack; r4-r11 and d8-d15 still hold its values here. */
  .section .ramfunc.PendSV_Handler,"ax",%progbits
  .global PendSV_Handler
  .type PendSV_Handler, %function
  .thumb_func
PendSV_Handler:
  push {r4, lr}
  bl cb_pending_context      @ r0 = context to save into, or 0
  pop {r4, lr}
  cbz r0, 2f
  stmia r0!, {r4-r11}
  vstmia r0!, {d8-d15}
  mrs r1, psp
  str r1, [r0], #4
  str lr, [r0]
  push {r4, lr}
  bl cb_did_save             @ snapshots the process stack, marks it set
  pop {r4, lr}
2:
  push {r4, lr}
  bl cb_context_to_load      @ r0 = context to resume, or 0
  pop {r4, lr}
  cbz r0, 3f
  ldmia r0!, {r4-r11}
  vldmia r0!, {d8-d15}
  ldr r1, [r0], #4
  msr psp, r1
  ldr lr, [r0]
3:
  bx lr
  .size PendSV_Handler, . - PendSV_Handler

/* Faults: hand the stacked frame and EXC_RETURN to C. */
  .section .text.Fault_Handler,"ax",%progbits
  .global Fault_Handler
  .type Fault_Handler, %function
  .thumb_func
Fault_Handler:
  tst lr, #4
  ite eq
  mrseq r0, msp
  mrsne r0, psp
  mov r1, lr
  mrs r2, ipsr
  b kernel_fault
  .size Fault_Handler, . - Fault_Handler

/* Reset_Entry: replace bootloader MPU with a single Strongly-Ordered region for
 * FMC LCD (0x60000000, 512 KiB) + PRIVDEFENA (so DTCM/ITCM/SRAM/Flash/periphs
 * work and 0x60000000 is NEVER cached by Cortex-M7 D-Cache!), disable SysTick,
 * switch MSP to _main_stack_top, and enter Reset_Handler. */
  .section .text.Reset_Entry,"ax",%progbits
  .global Reset_Entry
  .type Reset_Entry, %function
  .thumb_func
Reset_Entry:
  cpsid i
  ldr r0, =0xE000ED94        @ MPU_CTRL
  movs r1, #0
  str r1, [r0]
  ldr r2, =0xE000E010        @ SYST_CSR
  str r1, [r2]
  dsb sy
  isb sy
  /* Disable all 8 MPU regions first, then configure Region 0 = FMC LCD 0x60000000 (512 KiB, Strongly-Ordered). */
  ldr r2, =0xE000ED98        @ MPU_RNR
  ldr r3, =0xE000EDA0        @ MPU_RASR
  movs r1, #0
1:
  str r1, [r2]
  movs r4, #0
  str r4, [r3]
  adds r1, #1
  cmp r1, #8
  blo 1b
  /* Region 0: FMC LCD 0x60000000 (512 KiB, Strongly-Ordered, XN, RW/RW). */
  movs r1, #0
  str r1, [r2]               @ RNR = 0
  ldr r1, =0x60000000        @ RBAR = 0x60000000
  ldr r4, =0xE000ED9C
  str r1, [r4]
  ldr r1, =0x13000025        @ XN=1, AP=011, TEX=0,S=0,C=0,B=0, SIZE=18 (512 KiB), EN=1
  str r1, [r3]
  /* Region 1: 0x90000000..0x9FFFFFFF (256 MiB, No-Access, XN) blocks OOB speculative fetches. */
  movs r1, #1
  str r1, [r2]               @ RNR = 1
  ldr r1, =0x90000000
  str r1, [r4]
  ldr r1, =0x10000037        @ XN=1, AP=000, TEX=0,S=0,C=0,B=0, SIZE=27 (256 MiB), EN=1
  str r1, [r3]
  /* Region 2: External NOR flash 0x90000000 (8 MiB, Normal WBWA, Executable, RW/RW). */
  movs r1, #2
  str r1, [r2]               @ RNR = 2
  ldr r1, =0x90000000
  str r1, [r4]
  ldr r1, =0x030B002D        @ XN=0, AP=011, TEX=001,S=0,C=1,B=1 (WBWA), SIZE=22 (8 MiB), EN=1
  str r1, [r3]
  movs r1, #5                @ MPU_CTRL: PRIVDEFENA(2) | ENABLE(0)
  str r1, [r0]
  dsb sy
  isb sy
  ldr r0, =_main_stack_top
  msr msp, r0
  b Reset_Handler
  .size Reset_Entry, . - Reset_Entry

/* jump_to_userland(stack, entry): thread mode, process stack, privileged.
 * The main stack restarts empty for the handlers. */
  .section .text.jump_to_userland,"ax",%progbits
  .global jump_to_userland
  .type jump_to_userland, %function
  .thumb_func
jump_to_userland:
  ldr r2, =_main_stack_top
  msr msp, r2
  msr psp, r0
  movs r2, #2
  msr control, r2
  isb
  bx r1
  .size jump_to_userland, . - jump_to_userland
