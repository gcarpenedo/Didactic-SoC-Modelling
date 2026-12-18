/*
 * Name: benchmark_alu
 * Description:
 *    - microbenchmark: cycles for 16, 64 independent and 16, 64 dependent ALU
 * instructions
 */
#include "../benchmark_common/benchmark.h"

int main(void) {
  bench_init();
  uint32_t indep_16, indep_64, dep_16, dep_64;

  /* independent instructions: each addi writes t0 from zero, no instruction
   * waits on another
   */
  MEASURE(indep_16, asm volatile(".option push\n.option norvc\n" REPEAT_16(
                        "addi t0, zero, 1\n") ".option pop\n" :: : "t0"));
  MEASURE(indep_64, asm volatile(".option push\n.option norvc\n" REPEAT_64(
                        "addi t0, zero, 1\n") ".option pop\n" :: : "t0"));

  /* dependent instructions: each addi needs the result of the previous one */
  MEASURE(dep_16, asm volatile(".option push\n.option norvc\n" REPEAT_16(
                      "addi t0, t0, 1\n") ".option pop\n" :: : "t0"));
  MEASURE(dep_64, asm volatile(".option push\n.option norvc\n" REPEAT_64(
                      "addi t0, t0, 1\n") ".option pop\n" :: : "t0"));

  bench_report("overhead", bench_overhead);
  bench_report("alu_indep_16", indep_16);
  bench_report("alu_indep_64", indep_64);
  bench_report("alu_dep_16", dep_16);
  bench_report("alu_dep_64", dep_64);
  return 0;
}