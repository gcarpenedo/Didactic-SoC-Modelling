/*
 * Name: vp_benchmark
 * Description:
 *    - long-running program to measure the simulation speed of the VP
 *      (simulated cycles per second) and of the Questa RTL simulation
 *    - mixes integer arithmetic, multiplies, shifts, branches, and
 *      loads/stores to DMEM, in a loop repeated BENCH_ITERATIONS times
 * Notes:
 *    - BENCH_ITERATIONS sets the length. The default runs for tens of millions
 *      of cycles: run the VP with a time limit of 1000 ms or more. For Questa,
 *      build a short version, for example with -DBENCH_ITERATIONS=50.
 *    - prints the checksum on the UART so that the compiler cannot remove the
 *      loop and the VP and RTL results can be compared; returns 0
 *    - no C library (-nostdlib): no memset/memcpy, and .bss is not cleared by
 *      crt0.S, so the array is filled at run time
 *    - uart_print waits with a loop after each character and does not poll LSR
 */
#include "uart.h"
#include <stdint.h>

#ifndef BENCH_ITERATIONS
#define BENCH_ITERATIONS 13000
#endif

#define N 64 /* words in the working array: 256 bytes of the 4 KiB DMEM */

static uint32_t data[N];

/* Prints "sum xxxxxxxx" with the value in hexadecimal. */
static void print_checksum(uint32_t value) {
  char text[10]; /* 8 digits, newline, end of string */
  for (int i = 0; i < 8; i++) {
    uint32_t digit = (value >> (28 - 4 * i)) & 0xFu;
    text[i] = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
  }
  text[8] = '\n';
  text[9] = '\0';
  uart_print("sum ");
  uart_print(text);
}

int main(void) {
  uart_init();

  /* fill the array; the multiplier keeps GCC from turning it into memset */
  for (uint32_t i = 0; i < N; i++) {
    data[i] = i * 2654435761u;
  }

  uint32_t sum = 1;
  for (uint32_t it = 0; it < BENCH_ITERATIONS; it++) {
    for (uint32_t i = 0; i < N; i++) {
      uint32_t x = data[i];              /* load */
      x = x * 1103515245u + 12345u + it; /* multiply, add */
      x ^= x >> 13;                      /* shift, xor */
      data[i] = x;                       /* store */
      sum += x;
      if (x & 1u) { /* data-dependent branch */
        sum ^= i;
      } else {
        sum = (sum << 1) | (sum >> 31); /* rotate */
      }
    }
  }

  print_checksum(sum);
  return 0;
}
