# VP decisions and pinned environment

## Reconstruction baseline - 2026-11-05

### Toolchain and RTL revisions

- Questa Altera Starter FPGA Edition 2025.2 (simulator build 2025.05); Bender 0.32.1.
- MSYS2 UCRT64 `riscv64-unknown-elf-gcc` 16.1.0. Default flags in `sw/Makefile`: `-march=rv32imc -mabi=ilp32`; add `_zicsr` for CSR instructions.
- VP toolchain, native Windows in the MSYS2 UCRT64 terminal: Verilator 5.054, SystemC 3.0.3, GCC 16.2.0. A SystemC built with Visual Studio does not link with this GCC; use the MSYS2 package. Setup on a new machine, from the repository root:

  ```sh
  pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-verilator mingw-w64-ucrt-x86_64-systemc make
  make repository_init   # fetches vendor_ips/
  make -C vp run         # verilates Ibex, builds and runs the VP; output in build/vp/
  ```

- Comparison with the RTL (`scripts/vp/compare.py`, needs Python 3.9 or later, e.g. `pacman -S mingw-w64-ucrt-x86_64-python`):

  ```sh
  make -C vp ref TEST=hello   # runs the test on Questa (4 to 13 minutes) and saves vp/ref/hello/
  make -C vp check            # runs the VP on every saved reference and compares (seconds, no Questa)
  ```

  `check` compares the exit code, the UART bytes, the executed instructions and the cycles of each one. Run `ref` again when the program changes. The Questa licence allows one simulation at a time: close the GUI before `ref`.
- UART model: register accesses take the RTL number of cycles, but a character is sent in zero time (RTL: 4320 cycles at divisor 27) and LSR always reads "empty". Programs that poll LSR, or that write without waiting, do not match the RTL yet.
- GPIO model (`sw/vp_gpio`): the instance used is in `src/generated/SysCtrl_SS_0.v` (`PAD_NUM = 16`, `NBIT_PADCFG = 0`, so PADCFG keeps 2 bits per pin); `SysCtrl_peripherals_0.v` is not instantiated. The pins read the testbench pulls (`0xAAAA`), sampled when GPIOEN is written, with rising-edge interrupts in INTSTATUS. Not modelled: the 3-cycle input synchronizer, pins that change, pad direction and PMOD owner set in the controller (the VP assumes inputs owned by the system), the interrupt line to Ibex.
- SPI model (`sw/vp_spi`): `apb_spi_master` at `0x01030200`, registers indexed by `PADDR[5:2]` (aliases every `0x40`), FIFOs of 10 words. A transfer ends in zero time when STATUS is written. A write of N data bits takes `ceil(N/32) + 1` words from the TX FIFO, if there are that many: at the last bit `spi_master_tx` prefetches one more word, which is then dropped. A read pushes `ceil(N/32)` words of `0xFFFFFFFF` into the RX FIFO: in single mode the master samples `data1`, which nobody drives (the testbench lines are `tri1`, and the testbench slave only drives `data0`). Not modelled: the transfer time (STATUS is always IDLE), the bits on the wires, CMD/ADDR/dummy phases, quad mode, the state the prefetch leaves in the TX (a second write without a soft reset), pads set as outputs (RX would read 0), the interrupt lines.
- Student windows (`sw/vp_student`, `vp/src/models/student.h`): 64 KiB at `0x01050000`, window k (4 KiB) is APB_k and subsystem k: IMT `+0x0000`, TUM `+0x1000`, DTU `+0x2000`, KTH `+0x3000`, analog `+0x4000`. This was measured in Questa: the `idx` fields in `obi_icn_ss.sv` list them in the opposite order, but a read of `0x01050000` selects APB_0. A window answers only when `RST_CTRL` bit 0 (ICN), `RST_CTRL` bit k+1 and `SSk_CTRL` bit 0 (clock) are set. IMT, TUM and KTH are tie-offs with `PREADY = 0`, so in the RTL an access there, or to a subsystem that is not awake, waits forever (the testbench has no timeout); the VP prints a message and stops. Offsets above `+0x5000` give an OBI error. Analog: read-only status registers 0..3 at `0x0`-`0xC`, anything else gives `PSLVERR`. DTU: memory of 256 words (`0x000`-`0x3FF`, byte strobes), RegBlock (`0x800`-`0x80F`; Ibex writes Ibex->Leros and reads Leros->Ibex), SystemControl (`0xC00`, 3 bits), anything else gives an error. DTU accesses get their grant one cycle later than the other APB targets (its internal APB arbiter adds a setup cycle): `Target::DTU` in `obi_arbiter.h`. Not modelled: the Leros processor (it starts from its ROM when the DTU leaves reset; in `vp_student` the RTL reads 1 from all four Leros->Ibex registers, the VP reads 0), the DTU UART, GPIO and Ponte, the analog block, the interrupt lines, the high-speed clock, the reset synchronizers (the first cycles after a wake-up), a second reset of the DTU clearing its registers. Upstream `ss_analog_test` and `kthtest` use the measured addresses.
- `vp/verilate/ibex.flist` sets `-O2` for every file (`-CFLAGS` plus Verilator's `OPT_FAST` and `OPT_GLOBAL`): with this GCC, C++20 code that uses `std::string` fails to link at `-Os`, Verilator's default. Do not work around it with `-std=gnu++17`, because the MSYS2 SystemC library is built as C++20.
- Branch: `main`.
- Ibex: `8a3d46f095db817fafdad9de4d157ccb83a267fb` (`Bender.yml`). Wrapper: `RV32MFast`, `RV32BNone`, `RV32E=0`, FF regfile, no writeback stage/I-cache/PMP, `SecureIbex=0`, `MHPMCounterNum=0`; debug base `0x01020000`, boot `0x01040100`, fetch enable reset `0x5`.
- Root `Bender.lock` is ignored/absent. Commits below are the currently resolved `.bender/git/checkouts`; project constraints are in `Bender.yml`.

| Dependency | Commit |
| --- | --- |
| `apb` | `77ddf073f194d44b9119949d2421be59789e69ae` |
| `apb_gpio` | `f82caeb7f7d89427f05e9af5ed31e0675efe0d83` |
| `apb_uart` | `6c7dde3d749ac8274377745c105da8c8b8cd27c6` |
| `axi` | `2f395b176bee1c769c80f060a4345fda965bb04b` |
| `common_cells` | `1281545696eb3fcba50ec5b4275993476a3c710e` |
| `common_verification` | `fb1885f48ea46164a10568aeff51884389f67ae3` |
| `obi` | `ad1d48f025be540344960ea83b4bff39876f9b36` |
| `register_interface` | `146501d80052b61475cdc333d3aab4cd769fd5dc` |
| `riscv-dbg` | `618ee6e0e2610ef47e0dcc4df6748af3dffff731` |
| `tech_cells_generic` | `3a3de73632a06826b1bd9c65a0a2e92b32016845` |
| `vbench` | `ced0f7afe0cfb6a3588199b362859685d1902576` |

### Modeling decisions

- Use the upstream map documented in `recon.md`; DTU is `0x01052000`-`0x01052fff`, not the alternate fork map beginning at `0x01060000`.
- Preserve observed OBI/APB handshakes and the one-cycle SRAM grant bubble. The O2 trace shows one contention sequence only; it does not justify a global fixed-priority rule.
- Keep `mcycle` and `minstret` in the model with `MHPMCounterNum=0`; that value disables optional HPM counters only.
- Base memory starts at zero in this simulation, while firmware does not clear `.bss`; model both facts separately.
- Confirmed DTU base write and successful JTAG status are recorded in `sim/vcd/dtu_base_test.vcd` and `recon.md`.

## Changes to `sw/Makefile` (`hex_test`)

- **MSYS2 UCRT64:** `tr -d '\r\n'` instead of `tr -d '\n'`. The MSYS2 `xxd` ends its lines with `\r\n`; the leftover `\r` split instruction words and the program crashed.
- **All platforms:** `truncate -s %4 $(BUILD_DIR)/tmp.bin` after `objcopy`. It pads the binary to a whole number of 4-byte words. Without it, the byte swap skips a last partial word and the last bytes of the program are lost (seen as `alu_dep_64` printing `alu_dep_`). References saved before this fix, such as `vp/ref/hello/program.hex`, still end with a partial word.