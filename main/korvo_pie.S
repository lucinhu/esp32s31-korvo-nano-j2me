/*
 * ESP32-S31 PIE (128-bit vector) pixel kernels.
 *
 * S31 exposes the PIE vector register file only on HP Core 1.  Call these
 * functions only from a task executing on Core 1.  CFG and SAR are preserved;
 * vector registers are caller-saved and the FreeRTOS context switch saves
 * them for the owning task.
 */
.option arch, +xespv
.text

.balign 4
.global korvo_pie_argb565_convert_rows
.type korvo_pie_argb565_convert_rows, @function
/*
 * Convert height rows of width*4-byte ARGB8888 source pixels to RGB565,
 * ignoring the source alpha byte (processAlpha=false / ROP_SET).
 *
 * a0 = destination RGB565 row pointer
 * a1 = source ARGB8888 row pointer
 * a2 = width in pixels (multiple of 8)
 * a3 = height in rows (> 0)
 * a4 = destination stride in bytes (>= width*2)
 * a5 = source stride in bytes (>= width*4)
 *
 * Eight pixels (32 source bytes) are processed per iteration.
 */
korvo_pie_argb565_convert_rows:
    addi sp, sp, -16
    sw a6, 0(sp)
    sw a7, 4(sp)
    esp.movx.r.cfg t6
    sw t6, 8(sp)
    esp.movx.r.sar t6
    sw t6, 12(sp)

    lw t5, 8(sp)
    andi t5, t5, -241
    ori t5, t5, 3
    esp.movx.w.cfg t5
    li t5, 0
    esp.movx.w.sar t5

    /* Keep the five broadcast constants in q4..q7 and reload one (2048)
     * through q1 only after its input half has been consumed. */
    la t3, .Lkorvo_pie_m3
    esp.vldbc.16.ip q4, t3, 0        /* -3  */
    la t3, .Lkorvo_pie_31
    esp.vldbc.16.ip q5, t3, 0        /* 31  */
    la t3, .Lkorvo_pie_m5
    esp.vldbc.16.ip q6, t3, 0        /* -5  */
    la t3, .Lkorvo_pie_07e0
    esp.vldbc.16.ip q7, t3, 0        /* 0x07e0 */

    la t3, .Lkorvo_pie_2048        /* zero post-increment: reuse on every block */
    slli t0, a2, 1
    sub a6, a4, t0                  /* destination row gap */
    slli t0, a2, 2
    sub a7, a5, t0                  /* source row gap */

.Lkorvo_conv_row:
    mv t0, a2
.Lkorvo_conv_block:
    esp.vld.128.ip q0, a1, 16       /* pixels 0..3 */
    esp.vld.128.ip q1, a1, 16       /* pixels 4..7 */
    esp.vunzip.16 q0, q1            /* q0 = B|G<<8, q1 = R|A<<8 */
    esp.vsld.16 q2, q0, q4          /* q0 >> 3 */
    esp.andq q2, q2, q5             /* blue5 */
    esp.vsld.16 q3, q1, q4          /* q1 >> 3 = R>>3 (low byte) */
    esp.andq q3, q3, q5             /* red5 */
    esp.vldbc.16.ip q1, t3, 0
    esp.vmul.u16 q3, q3, q1         /* red5 << 11 */
    esp.orq q2, q2, q3
    esp.vsld.16 q0, q0, q6          /* (G<<8|B) >> 5 */
    esp.andq q0, q0, q7             /* (G>>2)<<5 */
    esp.orq q2, q2, q0
    esp.vst.128.ip q2, a0, 16
    addi t0, t0, -8
    bnez t0, .Lkorvo_conv_block

    add a0, a0, a6
    add a1, a1, a7
    addi a3, a3, -1
    bnez a3, .Lkorvo_conv_row

    lw t6, 12(sp)
    esp.movx.w.sar t6
    lw t6, 8(sp)
    esp.movx.w.cfg t6
    lw a7, 4(sp)
    lw a6, 0(sp)
    addi sp, sp, 16
    ret
.size korvo_pie_argb565_convert_rows, .-korvo_pie_argb565_convert_rows

.section .rodata
.balign 4
.Lkorvo_pie_m3:    .short -3
.Lkorvo_pie_31:    .short 31
.Lkorvo_pie_m5:    .short -5
.Lkorvo_pie_07e0:  .short 0x07e0
.Lkorvo_pie_2048:  .short 2048
