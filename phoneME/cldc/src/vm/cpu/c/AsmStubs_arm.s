/* ARM EABI C interpreter: no x87 precision stubs are necessary. */
.text
.arm
.align 2
.global end_of_the_world
end_of_the_world:
.section .note.GNU-stack,"",%progbits
