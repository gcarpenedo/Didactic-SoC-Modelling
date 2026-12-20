/*
 * Name: benchmark_dmem
 * Description:
 *    - microbenchmark: cycles for N = 16 and N = 64 loads, stores and
 *      loads followed by a use of the loaded value, in DMEM
 */
#include "../benchmark_common/benchmark.h"

/* a word in DMEM to read and write */
static volatile uint32_t word;

int main(void) {
  bench_init();
  uint32_t load_16, load_64, store_16, store_64, use_16, use_64;
  volatile uint32_t *address = &word;
  asm volatile("" : "+r"(address)); /* compute address now, before measuring */

  /* load: t0 = word */
  MEASURE(
      load_16,
      asm volatile(".option push\n.option norvc\n" REPEAT_16(
                       "lw t0, 0(%0)\n") ".option pop\n" ::"r"(address) : "t0",
                   "memory"));
  MEASURE(
      load_64,
      asm volatile(".option push\n.option norvc\n" REPEAT_64(
                       "lw t0, 0(%0)\n") ".option pop\n" ::"r"(address) : "t0",
                   "memory"));

  /* store: word = 0 */
  MEASURE(store_16,
          asm volatile(".option push\n.option norvc\n" REPEAT_16(
              "sw zero, 0(%0)\n") ".option pop\n" ::"r"(address) : "memory"));
  MEASURE(store_64,
          asm volatile(".option push\n.option norvc\n" REPEAT_64(
              "sw zero, 0(%0)\n") ".option pop\n" ::"r"(address) : "memory"));

  /* load then use: the addi needs the value the lw just loaded */
  MEASURE(use_16,
          asm volatile(".option push\n.option norvc\n" REPEAT_16(
                           "lw t0, 0(%0)\naddi t1, t0, 1\n") ".option pop\n" ::
                           "r"(address) : "t0",
                       "t1", "memory"));
  MEASURE(use_64,
          asm volatile(".option push\n.option norvc\n" REPEAT_64(
                           "lw t0, 0(%0)\naddi t1, t0, 1\n") ".option pop\n" ::
                           "r"(address) : "t0",
                       "t1", "memory"));

  bench_report("overhead", bench_overhead);
  bench_report("load_16", load_16);
  bench_report("load_64", load_64);
  bench_report("store_16", store_16);
  bench_report("store_64", store_64);
  bench_report("use_16", use_16);
  bench_report("use_64", use_64);
  return 0;
}