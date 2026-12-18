/*
 * Name: vp_dmem
 * Description:
 *    - tests data memory accesses: word, halfword and byte stores and loads,
 *      signed and unsigned loads, and a load right after a store
 *    - used to compare the VP with the RTL (make -C vp ref / check)
 * Notes:
 *    - self-checking: returns 0 if every test passed; otherwise bit n of the
 *      exit code is set when test n failed
 */
#include <stdint.h>

/* force memory access */
static volatile uint32_t buf[8];

int main(void) {
  uint32_t failed = 0; /* bit n set means test n failed */

  /* test1 word store, then word load back */
  buf[0] = 0x12345678u;
  if (buf[0] != 0x12345678u)
    failed |= 1u << 1;

  /* test2 byte stores into one word, then a word load */
  volatile uint8_t *b = (volatile uint8_t *)&buf[1];
  b[0] = 0x11;
  b[1] = 0x22;
  b[2] = 0x33;
  b[3] = 0x44;
  if (buf[1] != 0x44332211u)
    failed |= 1u << 2;

  /* test3 halfword stores into one word, then a word load */
  volatile uint16_t *h = (volatile uint16_t *)&buf[2];
  h[0] = 0xAAAA;
  h[1] = 0xBBBB;
  if (buf[2] != 0xBBBBAAAAu)
    failed |= 1u << 3;

  /* test4 signed vs. unsigned loads of the same byte and halfword */
  volatile uint8_t *byte_unsigned = (volatile uint8_t *)&buf[3];
  volatile int8_t *byte_signed = (volatile int8_t *)&buf[3];
  volatile uint16_t *half_unsigned = (volatile uint16_t *)&buf[4];
  volatile int16_t *half_signed = (volatile int16_t *)&buf[4];
  byte_unsigned[0] = 0x80;
  half_unsigned[0] = 0x8000;
  if (byte_signed[0] != -128)
    failed |= 1u << 4; /* lb:  sign-extended */
  if (byte_unsigned[0] != 128)
    failed |= 1u << 4; /* lbu: zero-extended */
  if (half_signed[0] != -32768)
    failed |= 1u << 4; /* lh:  sign-extended */
  if (half_unsigned[0] != 32768)
    failed |= 1u << 4; /* lhu: zero-extended */

  /* test5 back-to-back stores, then back-to-back loads */
  const uint32_t value = 0xCAFEF00Du;
  register uint32_t addr asm("a5") = (uint32_t)buf;
  uint32_t t0, t1, t2, t3;
  asm volatile(
      ".option push\n"
      ".option norvc\n" /* 4-byte instructions only */
      "sw %5, 0(%4)\n"  /* 4 stores in a row */
      "sw %5, 4(%4)\n"
      "sw %5, 8(%4)\n"
      "sw %5, 12(%4)\n"
      "lw %0, 0(%4)\n" /* 4 loads in a row, each into its own register */
      "lw %1, 4(%4)\n"
      "lw %2, 8(%4)\n"
      "lw %3, 12(%4)\n"
      ".option pop\n"
      : "=&r"(t0), "=&r"(t1), "=&r"(t2), "=&r"(t3) /* %0-%3: loaded values */
      : "r"(addr), "r"(value) /* %4: address, %5: value stored */
      : "memory");
  if (t0 != value || t1 != value || t2 != value || t3 != value)
    failed |= 1u << 5;

  return failed;
}