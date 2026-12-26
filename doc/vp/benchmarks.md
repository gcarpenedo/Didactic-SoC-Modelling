# Timing microbenchmarks

Each benchmark times blocks of N = 16 and N = 64 identical instructions with `mcycle` (a CSR that the CPU increments by one on every clock cycle). Cycles per instruction = (c64 - c16) / 48, so fixed costs cancel.

Each benchmark targets a part of the VP that is modelled by hand: the SRAM, the arbiter or the APB bridge.

| Benchmark | Measures | VP part tested |
|---|---|---|
| `benchmark_alu` | independent and dependent `addi` | SRAM fetch timing (grant bubble) |
| `benchmark_branch` | taken and not-taken branches, jumps | refetch from SRAM after a jump |
| `benchmark_dmem` | `lw`, `sw`, `lw` followed by its use | SRAM data access |
| `benchmark_imem` | `lw`, `sw` to IMEM | fetch and data competing for IMEM (arbiter) |
| `benchmark_periph` | `lw`, `sw` to a controller register and to the UART | CtrlRegs and the APB bridge |
| `benchmark_mix` | pairs: UART + controller, UART + DMEM, DMEM + IMEM | arbiter between different targets |

## Implementation details

### .option push / pop
Allows us to apply a given option in the measured sections of the benchmark.

### .option norvc
Turns off instruction shortening. As Ibex fetches 4 bytes at a time from SRAM we make sure we always know we are using 4 bytes instructions and not a mix of 2 bytes and 4 bytes.

### .option arch, +zicsr
Lets the assembler accept `csrr`, the instruction that reads a CSR such as `mcycle`.

### .balign 4
Starts each measured block at a 4-byte boundary, so every 4-byte instruction fits in one fetch word. Without it, a taken branch to a misaligned instruction costs 2 extra cycles.
