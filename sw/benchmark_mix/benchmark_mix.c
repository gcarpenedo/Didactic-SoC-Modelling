/*
 * Name: benchmark_mix
 * Description:
 *    - microbenchmark: cycles for N = 16 and N = 64 back-to-back pairs of
 *      accesses to different targets (UART, controller, DMEM, IMEM),
 *      to test how the arbiter handles one target after another
 */
#include "../benchmark_common/benchmark.h"

#define CTRL_PMOD_ADDRESS 0x01040024 /* PMOD select, only read here */
#define UART_SCR_ADDRESS 0x0103011C  /* UART scratch register, no effect */

static volatile uint32_t dmem_word;           /* .bss, in DMEM */
static const uint32_t imem_word = 0x12345678; /* .rodata, in IMEM */

int main(void) {
  bench_init();
  uint32_t uart_ctrl_16, uart_ctrl_64, uart_dmem_16, uart_dmem_64;
  uint32_t dmem_imem_16, dmem_imem_64;

  volatile uint32_t *ctrl = (volatile uint32_t *)CTRL_PMOD_ADDRESS;
  volatile uint32_t *uart = (volatile uint32_t *)UART_SCR_ADDRESS;
  volatile uint32_t *dmem = &dmem_word;
  volatile uint32_t *imem = (volatile uint32_t *)&imem_word;
  uint32_t scratch_value = 0x5A;
  /* compute addresses and values now, before measuring */
  asm volatile(""
               : "+r"(ctrl), "+r"(uart), "+r"(dmem), "+r"(imem),
                 "+r"(scratch_value));

  /* UART store, then controller load */
  MEASURE(uart_ctrl_16,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                  "sw %2, 0(%0)\nlw t0, 0(%1)\n") ".option pop\n" ::"r"(uart),
              "r"(ctrl), "r"(scratch_value) : "t0", "memory"));
  MEASURE(uart_ctrl_64,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                  "sw %2, 0(%0)\nlw t0, 0(%1)\n") ".option pop\n" ::"r"(uart),
              "r"(ctrl), "r"(scratch_value) : "t0", "memory"));

  /* UART store, then DMEM load */
  MEASURE(uart_dmem_16,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                  "sw %2, 0(%0)\nlw t0, 0(%1)\n") ".option pop\n" ::"r"(uart),
              "r"(dmem), "r"(scratch_value) : "t0", "memory"));
  MEASURE(uart_dmem_64,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                  "sw %2, 0(%0)\nlw t0, 0(%1)\n") ".option pop\n" ::"r"(uart),
              "r"(dmem), "r"(scratch_value) : "t0", "memory"));

  /* DMEM load, then IMEM load */
  MEASURE(dmem_imem_16,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_16(
                  "lw t0, 0(%0)\nlw t1, 0(%1)\n") ".option pop\n" ::"r"(dmem),
              "r"(imem) : "t0", "t1", "memory"));
  MEASURE(dmem_imem_64,
          asm volatile(
              ".option push\n.balign 4\n.option norvc\n" REPEAT_64(
                  "lw t0, 0(%0)\nlw t1, 0(%1)\n") ".option pop\n" ::"r"(dmem),
              "r"(imem) : "t0", "t1", "memory"));

  bench_report("overhead", bench_overhead);
  bench_report("uart_ctrl_16", uart_ctrl_16);
  bench_report("uart_ctrl_64", uart_ctrl_64);
  bench_report("uart_dmem_16", uart_dmem_16);
  bench_report("uart_dmem_64", uart_dmem_64);
  bench_report("dmem_imem_16", dmem_imem_16);
  bench_report("dmem_imem_64", dmem_imem_64);
  return 0;
}