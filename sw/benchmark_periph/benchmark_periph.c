/*
 * Name: benchmark_periph
 * Description:
 *    - microbenchmark: cycles for N = 16 and N = 64 back-to-back loads and
 *      stores to a controller register and to a UART register (APB)
 */
#include "../benchmark_common/benchmark.h"

#define CTRL_PMOD_ADDRESS 0x01040024 /* PMOD select, no effect if unchanged */
#define UART_SCR_ADDRESS 0x0103011C  /* UART scratch register, no effect */

int main(void) {
  bench_init();
  uint32_t ctrl_load_16, ctrl_load_64, ctrl_store_16, ctrl_store_64;
  uint32_t uart_load_16, uart_load_64, uart_store_16, uart_store_64;

  volatile uint32_t *ctrl = (volatile uint32_t *)CTRL_PMOD_ADDRESS;
  volatile uint32_t *uart = (volatile uint32_t *)UART_SCR_ADDRESS;
  uint32_t pmod_value = *ctrl; /* write back the value it already has */
  uint32_t scratch_value = 0x5A;
  /* compute addresses and values now, before measuring */
  asm volatile(""
               : "+r"(ctrl), "+r"(uart), "+r"(pmod_value), "+r"(scratch_value));

  /* controller register: load */
  MEASURE(ctrl_load_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                           "lw t0, 0(%0)\n") ".option pop\n" ::"r"(ctrl) : "t0",
                       "memory"));
  MEASURE(ctrl_load_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                           "lw t0, 0(%0)\n") ".option pop\n" ::"r"(ctrl) : "t0",
                       "memory"));

  /* controller register: store the same value back */
  MEASURE(ctrl_store_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                           "sw %1, 0(%0)\n") ".option pop\n" ::"r"(ctrl),
                       "r"(pmod_value) : "memory"));
  MEASURE(ctrl_store_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                           "sw %1, 0(%0)\n") ".option pop\n" ::"r"(ctrl),
                       "r"(pmod_value) : "memory"));

  /* UART scratch register: load */
  MEASURE(uart_load_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                           "lw t0, 0(%0)\n") ".option pop\n" ::"r"(uart) : "t0",
                       "memory"));
  MEASURE(uart_load_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                           "lw t0, 0(%0)\n") ".option pop\n" ::"r"(uart) : "t0",
                       "memory"));

  /* UART scratch register: store */
  MEASURE(uart_store_16,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                           "sw %1, 0(%0)\n") ".option pop\n" ::"r"(uart),
                       "r"(scratch_value) : "memory"));
  MEASURE(uart_store_64,
          asm volatile(".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                           "sw %1, 0(%0)\n") ".option pop\n" ::"r"(uart),
                       "r"(scratch_value) : "memory"));

  bench_report("overhead", bench_overhead);
  bench_report("ctrl_load_16", ctrl_load_16);
  bench_report("ctrl_load_64", ctrl_load_64);
  bench_report("ctrl_store_16", ctrl_store_16);
  bench_report("ctrl_store_64", ctrl_store_64);
  bench_report("uart_load_16", uart_load_16);
  bench_report("uart_load_64", uart_load_64);
  bench_report("uart_store_16", uart_store_16);
  bench_report("uart_store_64", uart_store_64);
  return 0;
}