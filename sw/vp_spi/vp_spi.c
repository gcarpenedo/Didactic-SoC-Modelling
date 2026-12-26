/*
 * Name: vp_spi
 * Description:
 *    - checks the SPI master of the VP against the RTL: write each register,
 *      read it back, address aliases, TX FIFO fill level and overflow, soft
 *      reset, then a write and two read transfers (FIFO levels, data received)
 *    - used to compare the VP with the RTL (make -C vp ref / check)
 * Notes:
 *    - exit code: bit n = check n failed; 0 = all as expected
 *    - the VP does a transfer at once, the RTL in about 2 cycles per bit:
 *      the program waits a fixed time after each one, so both see it done
 *    - the testbench pulls the SPI lines to 1 (tri1); its SPI slave answers
 *      only on CS0, so the transfers use CS1, except the last read
 */
#include <stdint.h>

#define SPI(offset) (*(volatile uint32_t *)(0x01030200u + (offset)))

#define STATUS  0x00u
#define CLKDIV  0x04u
#define SPICMD  0x08u
#define SPIADR  0x0Cu
#define SPILEN  0x10u
#define SPIDUM  0x14u
#define TXFIFO  0x18u
#define UNUSED  0x1Cu // no register
#define RXFIFO  0x20u
#define INTCFG  0x24u
#define INTSTA  0x28u

// STATUS, written
#define START_READ  (1u << 0)
#define START_WRITE (1u << 1)
#define SOFT_RESET  (1u << 4)
#define CS(n)       (1u << (8 + (n)))

// STATUS, read: words in the TX and RX FIFO, controller state (bit 0 = idle)
#define LEVELS(tx, rx) ((uint32_t)(tx) << 24 | (uint32_t)(rx) << 16 | 1u)

static uint32_t failed;
static uint32_t number;

// one check: record a failure if the value read is not the expected one
static void expect(uint32_t value, uint32_t expected) {
  if (value != expected) failed |= 1u << number;
  number++;
}

// longer than any transfer below in the RTL (about 2 cycles per bit)
static void wait_transfer(void) {
  for (volatile int i = 0; i < 100; i++) {
  }
}

int main(void) {
  // 1. registers that keep a value, with their masks
  SPI(CLKDIV) = 0xFFFFFFFFu;
  expect(SPI(CLKDIV), 0xFFu);                       // 0
  SPI(SPICMD) = 0x12345678u;
  expect(SPI(SPICMD), 0x12345678u);                 // 1
  SPI(SPIADR) = 0x9ABCDEF0u;
  expect(SPI(SPIADR), 0x9ABCDEF0u);                 // 2
  SPI(SPILEN) = 0xFFFFFFFFu;
  expect(SPI(SPILEN), 0xFFFF3F3Fu);                 // 3
  SPI(SPIDUM) = 0x12345678u;
  expect(SPI(SPIDUM), 0x12345678u);                 // 4
  SPI(INTCFG) = 0xFFFFFFFFu;
  expect(SPI(INTCFG), 0xDF1F1F1Fu);                 // 5

  // 2. registers that read 0, an offset without a register, an alias
  expect(SPI(INTSTA), 0);                           // 6
  expect(SPI(TXFIFO), 0);                           // 7
  expect(SPI(UNUSED), 0);                           // 8
  expect(SPI(0x40u + SPICMD), 0x12345678u);         // 9: only bits 5..2 count

  // settings for the transfers: fastest clock, no dummy cycles, no interrupts
  SPI(CLKDIV) = 0;
  SPI(SPIDUM) = 0;
  SPI(INTCFG) = 0;
  expect(SPI(STATUS), LEVELS(0, 0));                // 10

  // 3. TX FIFO: 3 words, then 9 more: it holds 10, the last 2 are lost
  for (uint32_t i = 0; i < 3; i++) SPI(TXFIFO) = 0xA0u + i;
  expect(SPI(STATUS), LEVELS(3, 0));                // 11
  for (uint32_t i = 3; i < 12; i++) SPI(TXFIFO) = 0xA0u + i;
  expect(SPI(STATUS), LEVELS(10, 0));               // 12
  SPI(STATUS) = SOFT_RESET;
  expect(SPI(STATUS), LEVELS(0, 0));                // 13: both FIFOs emptied

  // 4. write: 8-bit command, 64 data bits = 2 words, but the RTL TX also
  //    prefetches (and drops) a 3rd word at the last bit: FIFO ends empty
  SPI(SPILEN) = 64u << 16 | 8u;
  for (uint32_t i = 0; i < 3; i++) SPI(TXFIFO) = 0xB0u + i;
  SPI(STATUS) = CS(1) | START_WRITE;
  wait_transfer();
  expect(SPI(STATUS), LEVELS(0, 0));                // 14
  SPI(STATUS) = SOFT_RESET;

  // 5. read: 8-bit command, 64 data bits = 2 words into the RX FIFO
  SPI(STATUS) = CS(1) | START_READ;
  wait_transfer();
  expect(SPI(STATUS), LEVELS(0, 2));                // 15
  expect(SPI(RXFIFO), 0xFFFFFFFFu);                 // 16: lines pulled to 1
  expect(SPI(RXFIFO), 0xFFFFFFFFu);                 // 17
  expect(SPI(STATUS), LEVELS(0, 0));                // 18: reading takes them out

  // 6. read on CS0, where the testbench slave answers: 32 data bits
  SPI(SPILEN) = 32u << 16 | 8u;
  SPI(STATUS) = CS(0) | START_READ;
  wait_transfer();
  expect(SPI(RXFIFO), 0xFFFFFFFFu);                 // 19

  return (int)failed;
}
