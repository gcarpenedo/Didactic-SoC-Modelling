/*
 * Name: vp_student
 * Description:
 *    - checks the student windows of the VP against the RTL: wakes up the
 *      analog and DTU subsystems, reads the analog status registers, then
 *      the DTU control register, memory (words and one byte) and RegBlock
 *    - used to compare the VP with the RTL (make -C vp ref / check)
 * Notes:
 *    - exit code: bit n = check n failed; 0 = all as expected
 *    - windows (measured in Questa): IMT +0x0000, TUM +0x1000, DTU +0x2000,
 *      KTH +0x3000, analog +0x4000, so window k = subsystem k; IMT, TUM and
 *      KTH are tie-offs that never answer, so the program does not touch them
 *    - no access that gives an error: without a trap handler, mret runs the
 *      faulting instruction again forever
 *    - Leros (the DTU processor) starts from its ROM when the DTU leaves
 *      reset; the program puts it back in reset first, but by then Leros
 *      has written its RegBlock registers, so those are not checked
 */
#include <stdint.h>

#define CTRL(offset)    (*(volatile uint32_t *)(0x01040000u + (offset)))
#define RST_CTRL        CTRL(0x04u)
#define SS_CTRL(ss)     CTRL(0x0Cu + 4u * (ss))

#define ANALOG(offset)  (*(volatile uint32_t *)(0x01054000u + (offset)))
#define DTU(offset)     (*(volatile uint32_t *)(0x01052000u + (offset)))
#define DTU_BYTE(offset) (*(volatile uint8_t *)(0x01052000u + (offset)))

#define SS_DTU     2u
#define SS_ANALOG  4u

// DTU offsets
#define DTU_IMEM     0x000u // 256 words
#define DTU_REGS     0x800u // 4 registers
#define DTU_SYS_CTRL 0xC00u // bit 0 Leros reset, bit 1 boot from RAM, bit 2 UART loopback

static uint32_t failed;
static uint32_t number;

// one check: record a failure if the value read is not the expected one
static void expect(uint32_t value, uint32_t expected) {
  if (value != expected) failed |= 1u << number;
  number++;
}

// the subsystem resets go through 2-flop synchronizers: wait a few cycles
static void wait_wake_up(void) {
  for (volatile int i = 0; i < 10; i++) {
  }
}

int main(void) {
  // 1. wake up: clocks on, then ICN (bit 0) and subsystems (bit ss+1) out of reset
  SS_CTRL(SS_ANALOG) = 1u;
  SS_CTRL(SS_DTU) = 1u;
  RST_CTRL = 1u | 1u << (SS_DTU + 1u) | 1u << (SS_ANALOG + 1u);
  wait_wake_up();

  // 2. analog: four read-only status registers tied to 0..3
  expect(ANALOG(0x0u), 0u);                           // 0
  expect(ANALOG(0x4u), 1u);                           // 1
  expect(ANALOG(0x8u), 2u);                           // 2
  expect(ANALOG(0xCu), 3u);                           // 3

  // 3. DTU control register: 0 after reset, keeps 3 bits; Leros back in reset
  expect(DTU(DTU_SYS_CTRL), 0u);                      // 4
  DTU(DTU_SYS_CTRL) = 0xFFFFFFFDu;                    // reset, no boot from RAM, loopback
  expect(DTU(DTU_SYS_CTRL), 0x5u);                    // 5

  // 4. DTU memory: first and last word, an untouched word, one byte
  DTU(DTU_IMEM) = 0x12345678u;
  DTU(DTU_IMEM + 0x3FCu) = 0xCAFEF00Du;
  expect(DTU(DTU_IMEM), 0x12345678u);                 // 6
  expect(DTU(DTU_IMEM + 0x3FCu), 0xCAFEF00Du);        // 7
  expect(DTU(DTU_IMEM + 0x4u), 0u);                   // 8: memory starts at 0
  DTU_BYTE(DTU_IMEM + 1u) = 0xABu;
  expect(DTU(DTU_IMEM), 0x1234AB78u);                 // 9: only byte 1 changes

  // 5. RegBlock: Ibex writes Ibex->Leros and reads Leros->Ibex. The Leros
  //    ROM program writes those before step 3 stops it (the RTL reads 1 in
  //    all four), the VP does not model Leros: no check, accesses for timing
  DTU(DTU_REGS) = 0xDEADBEEFu;
  (void)DTU(DTU_REGS);
  (void)DTU(DTU_REGS + 0xCu);

  return (int)failed;
}
