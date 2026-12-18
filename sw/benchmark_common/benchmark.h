/*
 * Name: bench
 * Description:
 *    - measurement harness for the VP benchmarks: reads the cycle and
 *      instruction counters, measures a region of code, prints results
 * Notes:
 *    - call bench_init() first; print results only after the measured regions
 *      (uart_print waits in a loop and would distort the cycle counts)
 */
#ifndef BENCH_H
#define BENCH_H

#include <stdint.h>
#include "uart.h"

/* cycle counter (CSR mcycle) */
static inline uint32_t read_mcycle(void) {
  uint32_t value;
  asm volatile(".option push\n"
               ".option arch, +zicsr\n" /* accept csrr with -march=rv32imc */
               "csrr %0, mcycle\n"
               ".option pop\n"
               : "=r"(value)
               :
               : "memory");
  return value;
}

/* retired-instruction counter (CSR minstret) */
static inline uint32_t read_minstret(void) {
  uint32_t value;
  asm volatile(".option push\n"
               ".option arch, +zicsr\n"
               "csrr %0, minstret\n"
               ".option pop\n"
               : "=r"(value)
               :
               : "memory");
  return value;
}

/* repete instructions */
#define REPEAT_4(s) s s s s
#define REPEAT_16(s) REPEAT_4(s) REPEAT_4(s) REPEAT_4(s) REPEAT_4(s)
#define REPEAT_64(s) REPEAT_16(s) REPEAT_16(s) REPEAT_16(s) REPEAT_16(s)

/* cost of two back-to-back mcycle reads, measured by bench_init() */
static uint32_t bench_overhead;

/* MEASURE(result, code): cycles spent in code, without the reads' own cost */
#define MEASURE(result, code)                    \
  do {                                           \
    uint32_t start_ = read_mcycle();             \
    code;                                        \
    uint32_t end_ = read_mcycle();               \
    (result) = end_ - start_ - bench_overhead;   \
  } while (0)

static inline void bench_init(void) {
  uart_init();
  uint32_t first = read_mcycle();
  uint32_t second = read_mcycle();
  bench_overhead = second - first;
}

static void bench_report(const char *name, uint32_t value) {
  char text[12];
  int pos = 10;
  text[10] = '\n';
  text[11] = '\0';

  /* write the digits from right to left */
  do {
    pos--;
    text[pos] = '0' + value % 10;  /* last digit as a character */
    value = value / 10;            /* remove the last digit */
  } while (value != 0);

  uart_print(name);
  uart_print(" ");
  uart_print(&text[pos]);          /* start at the first digit */
}

#endif