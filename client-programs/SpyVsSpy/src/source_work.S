/* Production work callback for translated, explicitly timed instructions.
 * The linked event provider determines eligible service and interrupt time.
 * This accounts only for callers that actually supply original work; it does
 * not turn untimed native routines into timed source execution.
 */
.section .text.spy_work_instruction,"ax",@progbits
.global spy_work_instruction
spy_work_instruction:
    jmp spy_source_clock_work
