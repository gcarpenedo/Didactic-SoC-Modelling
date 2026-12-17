/*
 * Name: vp_arbiter
 * Description:
 *    - stresses the SRAM grant pause and the instruction/data contention on IMEM
 *    - used to compare the instruction trace of the VP with the RTL one
 * Notes:
 *    - returns a checksum, not 0: the testbench prints "JTAG RETURN FAILURE:
 *      core status: 0x0000005e". Compare the value with the VP exit code (94).
 *    - the data read from IMEM is the program itself, so the checksum changes if
 *      the code or the compiler changes
 */
#include <stdint.h>

static volatile uint32_t buf[8];

int main(void) {
    uint32_t sum = 0;
    register uint32_t imem asm("a4") = 0x01000080u;
    register uint32_t dmem asm("a5") = (uint32_t)buf;

    asm volatile(
        "li t2, 3\n"
        "1:\n"
        ".option push\n"
        ".option norvc\n"
        // back-to-back loads from IMEM
        "lw t0, 0(%1)\n"
        "lw t1, 4(%1)\n"
        "add %0, %0, t0\n"
        "lw t0, 8(%1)\n"
        "add %0, %0, t1\n"
        "add %0, %0, t0\n"
        // DMEM store then load
        "sw %0, 0(%2)\n"
        "lw t1, 0(%2)\n"
        "nop\n"
        "nop\n"
        // IMEM and DMEM accesses mixed
        "lw t0, 12(%1)\n"
        "sw t0, 4(%2)\n"
        "lw t1, 4(%2)\n"
        "lw t0, 0(%1)\n"
        ".option pop\n"
        // compressed code: the prefetch buffer fills up and fetches pause
        "c.nop\n"
        "c.nop\n"
        "c.nop\n"
        "lw t0, 0(%1)\n"
        "c.nop\n"
        "c.nop\n"
        "c.nop\n"
        "c.nop\n"
        "c.nop\n"
        "lw t1, 4(%1)\n"
        "lw t0, 8(%1)\n"
        "c.nop\n"
        // long operations: the instruction port goes idle
        "mul t1, t1, t0\n"
        "lw t0, 0(%1)\n"
        "div t1, t1, t0\n"
        "lw t0, 4(%1)\n"
        "lw t1, 8(%1)\n"
        "xor %0, %0, t0\n"
        "addi t2, t2, -1\n"
        "bnez t2, 1b\n"
        : "+r"(sum)
        : "r"(imem), "r"(dmem)
        : "t0", "t1", "t2", "memory");

    return (int)(sum & 0xff);
}
