/*
 * Name: benchmark_imem
 * Description:
 *    - microbenchmark: cycles for N = 16 and N = 64 loads and stores to IMEM
 *      (data accesses to the instruction memory, competing with fetch)
 */
#include "../benchmark_common/benchmark.h"

/* const data goes to .rodata, which the linker script places in IMEM */
static const uint32_t imem_word = 0x12345678;

int main(void) {
  bench_init();
  uint32_t load_16, load_64, store_16, store_64;
  volatile uint32_t *address = (volatile uint32_t *)&imem_word;
  asm volatile("" : "+r"(address)); /* compute address now, before measuring */

  /* load from IMEM: t0 = imem_word */
  MEASURE(
      load_16,
      asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                       "lw t0, 0(%0)\n") ".option pop\n" ::"r"(address) : "t0",
                   "memory"));
  MEASURE(
      load_64,
      asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                       "lw t0, 0(%0)\n") ".option pop\n" ::"r"(address) : "t0",
                   "memory"));

  /* store to IMEM: imem_word = 0 */
  MEASURE(store_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
              "sw zero, 0(%0)\n") ".option pop\n" ::"r"(address) : "memory"));
  MEASURE(store_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
              "sw zero, 0(%0)\n") ".option pop\n" ::"r"(address) : "memory"));

  bench_report("overhead", bench_overhead);
  bench_report("load_16", load_16);
  bench_report("load_64", load_64);
  bench_report("store_16", store_16);
  bench_report("store_64", store_64);
  return 0;
}