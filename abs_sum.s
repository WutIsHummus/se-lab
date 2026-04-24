.arch armv8-a
.text
.align 2
.global abs_sum
.type abs_sum, %function

// Compute the sum of the absolute value of values in the array.
// x0: address of long array[32]
// x1: size of array (32)
abs_sum:
    // Modify below here
    movz    x2, #0              // Running sum.
    mvn     x7, xzr             // Constant -1 for decrement

    // Empty array
    subs    x1, x1, xzr
    b.eq    .done

.loop:
    ldur    x3, [x0, #0]        // Load array element.
    add     x0, x0, #8          // Advance pointer early to hide load-use delay

    // mask = x3 >> 63; abs = (x3 ^ mask) - mask
    asr     x4, x3, #63
    eor     x3, x3, x4
    subs    x3, x3, x4

    adds    x2, x2, x3          // tot abs value
    adds    x1, x1, x7          // size decrement and set flags 
    b.ne    .loop

.done:
    adds    x0, xzr, x2         // Move sum into x0.
    ret
.size   abs_sum, .-abs_sum
