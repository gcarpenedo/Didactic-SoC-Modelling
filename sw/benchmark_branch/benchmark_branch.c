/*
 * Name: benchmark_branch
 * Description:
 *    - microbenchmark: cycles for N = 16 and N = 64 taken branches,
 *      not-taken branches and jumps
 */
#include "../benchmark_common/benchmark.h"

int main(void) {
  bench_init();
  uint32_t taken_16, taken_64, ntaken_16, ntaken_64, jump_16, jump_64;

  /* taken branch: 0 == 0 is always true, jumps to the next instruction */
  MEASURE(taken_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
              "beq zero, zero, 1f\n1:\n") ".option pop\n"));
  MEASURE(taken_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
              "beq zero, zero, 1f\n1:\n") ".option pop\n"));

  /* not-taken branch: 0 != 0 is always false, falls through */
  MEASURE(ntaken_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
              "bne zero, zero, 1f\n1:\n") ".option pop\n"));
  MEASURE(ntaken_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
              "bne zero, zero, 1f\n1:\n") ".option pop\n"));

  /* unconditional jump to the next instruction */
  MEASURE(jump_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
              "j 1f\n1:\n") ".option pop\n"));
  MEASURE(jump_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
              "j 1f\n1:\n") ".option pop\n"));

  bench_report("overhead", bench_overhead);
  bench_report("taken_16", taken_16);
  bench_report("taken_64", taken_64);
  bench_report("ntaken_16", ntaken_16);
  bench_report("ntaken_64", ntaken_64);
  bench_report("jump_16", jump_16);
  bench_report("jump_64", jump_64);
  return 0;
}