/*
 * Name: vp_gpio
 * Description:
 *    - checks the GPIO registers of the VP against the RTL: write each
 *      register, read it back, SET/CLR, address aliases, pins that do not
 *      exist (PAD_NUM = 16), then the input path (GPIOEN, PADIN, INTSTATUS)
 *    - used to compare the VP with the RTL (make -C vp ref / check)
 * Notes:
 *    - exit code: bit n = check n failed; 0 = all as in the RTL
 *    - the expected values come from a Questa run (src/generated/SysCtrl_SS_0.v:
 *      apb_gpio with PAD_NUM = 16, NBIT_PADCFG = 0, which keeps 2 bits per pin)
 *    - the testbench pulls the even pins to 0 and the odd pins to 1 (tri0/tri1),
 *      so the inputs read 0xAAAA
 */
#include <stdint.h>
#include "soc_ctrl.h"

#define GPIO(offset) (*(volatile uint32_t *)(0x01030000u + (offset)))

#define PADDIR     0x00u
#define GPIOEN     0x04u
#define PADIN      0x08u
#define PADOUT     0x0Cu
#define PADOUTSET  0x10u
#define PADOUTCLR  0x14u
#define INTEN      0x18u
#define INTTYPE0   0x1Cu // pins 0-15, 2 bits each
#define INTTYPE1   0x20u // pins 16-31: do not exist
#define INTSTATUS  0x24u
#define PADCFG0    0x28u // pins 0-7, one 4-bit field each
#define PADCFG1    0x2Cu // pins 8-15
#define PADCFG2    0x30u // pins 16-23: do not exist
#define PADDIR_HI  0x38u // pins 32-63: do not exist
#define UNUSED     0x70u // no register

static uint32_t failed;
static uint32_t number;

// one check: record a failure if the value read is not the expected one
static void expect(uint32_t value, uint32_t expected) {
  if (value != expected) failed |= 1u << number;
  number++;
}

int main(void) {
  pmod_target(5); // the pins belong to the system controller, like in gpio.c

  // 1. registers that keep a value: only the bits of the 16 pins remain
  GPIO(PADDIR) = 0xFFFFFFFFu;
  expect(GPIO(PADDIR), 0xFFFFu);                    // 0
  GPIO(PADOUT) = 0x12345678u;
  expect(GPIO(PADOUT), 0x5678u);                    // 1
  GPIO(INTTYPE0) = 0xFFFFFFFFu;
  expect(GPIO(INTTYPE0), 0xFFFFFFFFu);              // 2
  GPIO(PADCFG0) = 0x12345678u;
  expect(GPIO(PADCFG0), 0x12301230u);               // 3: 2 bits of each field
  GPIO(PADCFG1) = 0xFFFFFFFFu;
  expect(GPIO(PADCFG1), 0x33333333u);               // 4

  // 2. SET and CLR change PADOUT and read as 0
  GPIO(PADOUTSET) = 0xFFFFFF81u;
  expect(GPIO(PADOUT), 0xFFF9u);                    // 5
  GPIO(PADOUTCLR) = 0x18u;
  expect(GPIO(PADOUT), 0xFFE1u);                    // 6
  expect(GPIO(PADOUTSET), 0);                       // 7
  expect(GPIO(PADOUTCLR), 0);                       // 8

  // 3. pins that do not exist and an offset without a register
  GPIO(INTTYPE1) = 0xFFFFFFFFu;
  expect(GPIO(INTTYPE1), 0);                        // 9
  GPIO(PADCFG2) = 0xFFFFFFFFu;
  expect(GPIO(PADCFG2), 0);                         // 10
  GPIO(PADDIR_HI) = 0xFFFFFFFFu;
  expect(GPIO(PADDIR_HI), 0);                       // 11
  GPIO(UNUSED) = 0xFFFFFFFFu;
  expect(GPIO(UNUSED), 0);                          // 12

  // 4. only address bits 6..2 count: 0x80 + x is the same register as x
  GPIO(0x80u + PADOUT) = 0x5Au;
  expect(GPIO(PADOUT), 0x5Au);                      // 13
  expect(GPIO(0x80u + PADDIR), 0xFFFFu);            // 14

  // 5. inputs: with GPIOEN = 0 the input flip-flops do not sample the pins
  expect(GPIO(PADIN), 0);                           // 15

  // 6. enable the inputs, with an interrupt on every rising edge
  GPIO(INTTYPE0) = 0x55555555u; // 01 = rising edge, for each pin
  GPIO(INTEN) = 0xFFFFu;
  GPIO(GPIOEN) = 0xFFFFFFFFu;
  expect(GPIO(GPIOEN), 0xFFFFu);                    // 16
  for (volatile int i = 0; i < 10; i++) {
  }
  expect(GPIO(PADIN), 0xAAAAu);                     // 17: the testbench pulls
  // the pins that rose from 0 are the pins that read 1 now
  expect(GPIO(INTSTATUS), 0xAAAAu);                 // 18
  expect(GPIO(INTSTATUS), 0);                       // 19: reading clears it

  return (int)failed;
}
