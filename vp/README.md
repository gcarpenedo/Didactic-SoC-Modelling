# A Calibrated SystemC/TLM Virtual Prototype of the Didactic SoC

In this project we built a virtual prototype (VP) of the Didactic SoC.
Its CPU is the real Ibex RTL, which we compile to C++ with Verilator, so the timing of the CPU itself is exact.
We wrote the memories, the interconnect and the peripherals by hand as SystemC/TLM-2.0 models, and we calibrated their timing against the Questa simulation of the RTL.

The VP reaches the two goals we set:

- It is exact: all 17 of our test programs produce the same UART output and the same exit code as in the RTL simulation,
and every executed instruction retires in the same clock cycle.
- It is also fast: it simulates about 330 000 cycles per second while writing the instruction trace, which is about 650 times faster than Questa, and about  510 000 cycles per second without the trace.

We organised this report in five parts: 
- [how to reproduce our results](#how-to-reproduce)
- [the design](#design)
- [the accuracy results](#accuracy)
- [the speed results](#speed)
- [the limitations](#limitations). 

The last section lists the [further documentation](#further-documentation).

## How to reproduce

We ran all commands in the MSYS2 UCRT64 terminal on Windows, from the root of the repository.

### Setup

The VP needs GCC, Verilator, SystemC and Python from MSYS2.
The second command fetches the Ibex RTL and the other dependencies of the SoC.

```sh
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-verilator \
       mingw-w64-ucrt-x86_64-systemc mingw-w64-ucrt-x86_64-python
make repository_init
```

You only need the RISC-V toolchain (`riscv64-unknown-elf-gcc`) to build new programs, and Questa to produce new RTL references.
We list the exact versions of all the tools we used in [doc/vp/decisions.md](../doc/vp/decisions.md).

### Accuracy

We compare the VP with the RTL using two commands.
`make -C vp ref TEST=<name>` runs the program `sw/<name>` in Questa and saves its trace, UART output, exit code and hex file in `vp/ref/<name>/`. This takes from a few minutes to an hour per program, and the Questa licence allows only one simulation at a time.
`make -C vp check` then builds the VP if needed, runs every saved program on it,
and compares the results with the saved Questa run, which takes a few seconds.

```sh
make -C vp check                  # all saved references
make -C vp check TEST=hello       # one program
make -C vp ref TEST=hello         # new Questa reference (needs Questa)
```

You can also run any program on the VP directly:

```sh
make -C vp run RUN_ARGS="$PWD/vp/ref/hello/program.hex"
```

### Speed

For the speed measurements we use a separate build in `vp/benchmark/`.
It is the same VP with a timer around the simulation, and it prints the number of simulated cycles, the wall-clock time and the rate at the end of each run.
Its first argument is the longest simulated time in milliseconds, and `+ibex_tracer_enable=0` turns the trace off.
The `VARIANT`, `OPT` and `VFLAGS` variables select other build options,
for example `make -C vp/benchmark VARIANT=o3 OPT=-O3`.

```sh
make -C vp/benchmark
make -C vp/benchmark run HEX=vp/ref/benchmark_alu/program.hex ARGS="100 +ibex_tracer_enable=0"
python scripts/vp/plot_speed.py   # redraws the figures of this report (needs matplotlib)
```

[doc/vp/speed.md](../doc/vp/speed.md) gives the exact loops we used to produce every table of the speed section.

## Design

The code of the VP is in [vp/src](src), and the top level, `main.cpp`, connects the parts shown below.

```mermaid
flowchart LR
    ibex["Ibex<br/>(Verilated RTL)"]
    arb["ObiArbiter"]
    ai["ObiAdapter I"]
    ad["ObiAdapter D"]
    router["Router"]

    ibex -- "instruction OBI" --> ai
    ibex -- "data OBI" --> ad
    ibex -. "req, addr" .-> arb
    arb -. "gnt" .-> ibex
    ai -- "TLM" --> router
    ad -- "TLM" --> router

    router --> sram["Sram<br/>IMEM + DMEM<br/>0x0100_0000"]
    router --> eot["EndOfTest<br/>0x0102_0380"]
    router --> gpio["Gpio<br/>0x0103_0000"]
    router --> uart["Uart<br/>0x0103_0100"]
    router --> spi["Spi<br/>0x0103_0200"]
    router --> ctrl["CtrlRegs<br/>0x0104_0000"]
    router --> student["StudentArea<br/>0x0105_0000"]
```

For the CPU we use the `ibex_top_tracing` module, verilated with the same parameters as in the SoC (fast multiplier, no cache, no PMP). It runs on a 10 ns SystemC clock, like the 100 MHz RTL, and its tracer writes the same instruction trace as in Questa, which is what our accuracy check compares.

Ibex has two OBI ports, one for instruction fetches and one for data.
We connect each port to an OBI adapter (`adapters/obi_adapter.h`), which turns every granted OBI request into a TLM `b_transport` call.
The target adds a delay to the call, the adapter rounds this delay up to whole clock cycles (at least one), and it raises `rvalid` with the read data after that number of cycles.

The arbiter (`models/obi_arbiter.h`) watches the requests of both ports and decides when each one is granted.
With it we reproduce the timing of the OBI crossbar of the SoC.
Each target (IMEM, DMEM, the controller, the peripherals and the DTU subsystem) serves one request at a time, and when an instruction fetch and a data access want the same target, they are granted in turn.
A memory cannot accept a new request in the cycle after it accepted one, because the SRAM of the RTL drops its grant while it answers.
The peripherals and the student subsystems are behind OBI-to-APB bridges, which delay the grant by one cycle, or by two cycles for the DTU subsystem, whose internal APB arbiter adds a setup cycle.

The router (`models/router.h`) sends each transaction to the model that owns its address, using the address map of the RTL.
We wrote each model as a TLM target that adds one clock cycle (10 ns) to the delay.
`Sram` holds IMEM and DMEM; we write the program into it before the simulation starts, whereas the RTL testbench loads it over JTAG.
`EndOfTest` is the status word that `crt0.S` writes when `main` returns, and this write stops the simulation.
`CtrlRegs` contains the controller registers, including the boot address, the fetch enable and the reset and clock controls of the student subsystems.
`Uart`, `Gpio` and `Spi` model the standard peripherals at the register level.
`StudentArea` covers the five student subsystem windows: we model the memory and registers of the DTU subsystem and the status registers of the analog block, while the other subsystems are tie-offs, as they are in the RTL.

### Calibration

Our VP has only a few timing parameters: one cycle of latency for every model,
the gap of one cycle after each SRAM access, one extra grant cycle for the APB bridge and two for the DTU subsystem.
We set them from waveforms of the RTL simulation, which we stored in `sim/vcd/`.
These waveforms show the OBI and APB handshakes of the programs `hello`, `dtutest` and `dtu_base_test`, and a collision between an instruction fetch and a data access in IMEM.
In [doc/vp/recon.md](../doc/vp/recon.md) we give the measurement behind each value.

## Accuracy

`make -C vp check` compares the VP with a saved Questa run of each program.
We count a program as passing only if the UART output and the exit code are identical,
and if every executed instruction has the same address and retires in the same cycle as in the RTL.
All 17 programs pass, so the cycle error is zero for each of them.
They fall into three groups:

| Group | Programs | Instructions | RTL cycles | Cycle error |
|---|---|---:|---:|---:|
| Unmodified upstream firmware | `blink`, `hello`, `gpio`, `spi`, `reg_ctrl` | 66 736 | 134 039 | 0 |
| Tests of single models | `vp_arbiter`, `vp_dmem`, `vp_o2_imem`, `vp_gpio`, `vp_spi`, `vp_student` | 2 507 | 6 109 | 0 |
| Timing microbenchmarks | `benchmark_alu`, `_branch`, `_dmem`, `_imem`, `_periph`, `_mix` | 1 676 471 | 3 523 970 | 0 |

The upstream firmware shows that the VP runs the existing programs of the SoC without modification.
We wrote the tests of single models to exercise each model in isolation.
We wrote the timing microbenchmarks after we had calibrated the models, and they matched the RTL without any change to the models,
so they test the VP on programs that we did not use to tune it.
Each microbenchmark times blocks of 16 and of 64 identical instructions with the `mcycle` counter,
so that the fixed costs cancel when we subtract the two times ([doc/vp/benchmarks.md](../doc/vp/benchmarks.md)).
The VP measures exactly the same costs as the RTL:

| Benchmark | Part of the VP tested | Cycles per instruction, VP and RTL |
|---|---|---|
| `benchmark_alu` | fetch timing of the SRAM | `addi`: 2 |
| `benchmark_branch` | refetch after a jump | taken branch or jump: 4, branch not taken: 2 |
| `benchmark_dmem` | data accesses to the SRAM | `lw`: 2, `sw`: 2, `lw` followed by its use: 4 |
| `benchmark_imem` | fetch and data competing for IMEM | `lw`: 4, `sw`: 4 |
| `benchmark_periph` | controller and APB bridge | controller access: 2, UART access: 3 |
| `benchmark_mix` | arbitration between targets | UART + controller: 5, UART + DMEM: 5, DMEM + IMEM: 6 |

While producing these results, we found and fixed two problems outside the models.
First, Ibex only starts in machine mode if its reset has a falling edge,
so `main.cpp` now drives the reset high for 1 ns before pulling it low.
Second, `sw/Makefile` produced corrupted hex files under MSYS2 and lost the last bytes of some programs;
we describe both fixes in [doc/vp/decisions.md](../doc/vp/decisions.md).

## Speed

We made all measurements on one laptop with an Intel Core i7-1260P and 16 GB of RAM, running Windows 11.
The VP values are medians of 5 runs that we made in one session.
Measurements we made on different days varied by up to 25 %, so the rates should be read with that accuracy.
All tables and the details of our method are in [doc/vp/speed.md](../doc/vp/speed.md).

### Simulation rate

We measured the simulation rate with `sw/vp_benchmark`, a loop of arithmetic, multiplications, branches and DMEM accesses.
We built the program once with 100 iterations and once with 300, and ran both versions on both simulators.
The rate is the difference in simulated cycles divided by the difference in wall-clock time.
Everything except the 200 extra iterations cancels in this difference,
including the 10 ms of reset and JTAG loading that only Questa simulates.

![Simulation rate of Questa and of the VP](../doc/vp/figures/speed_rate.svg)

| Simulator | Rate | Speed-up |
|---|---|---|
| Questa (RTL) | 510 cycles/s | 1× |
| VP, tracer on | 329 k cycles/s | ≈ 650× |
| VP, tracer off | 514 k cycles/s | ≈ 1000× |

Questa always writes the instruction trace, so the fair comparison is with the VP's tracer on:
our VP is then about 650 times faster than Questa.
In our project proposal we expected 100 000 to 200 000 cycles per second, and the VP is above that range.

### Whole programs

When we run a microbenchmark from start to end, it takes between 37 and 81 minutes in Questa
and between 1 and 3 seconds on the VP, which is 1200 to 2900 times faster.
These ratios are larger than the ratio of the rates, because Questa also simulates the reset, the JTAG loading and the time the UART takes to send each character, which our VP skips.

![VP simulation rate for each microbenchmark](../doc/vp/figures/speed_benchmarks.svg)

### What the speed depends on

The rate is almost the same for every microbenchmark, between 340 and 353 k cycles/s with the trace and between 520 and 531 k without it,
although each microbenchmark accesses different models.
Adding the GPIO, SPI and student subsystem models did not make the VP slower either.
We conclude that most of the simulation time is spent in the Verilated Ibex rather than in our TLM models, and that writing the trace takes about a third of the time.

The build options of the VP have no useful effect.
Compiling with `-O3`, or with Verilator's `--x-initial fast`, changes the rate by less than 2 %, which is within our measurement noise.
Verilator's `--threads 2` makes the VP about 10 % slower, because Ibex is too small for the work of each clock edge to be shared efficiently between two cores.
We therefore build the VP with `-O2` on a single thread.

## Limitations

We did not model some behaviour of the SoC.
Our UART sends each character in zero time, whereas the RTL needs 4320 cycles, and its status register always reads "empty", so a program that polls this register or depends on the transmit time does not match the RTL.
Our GPIO model leaves out the input synchronizer, pins that change during the run and the interrupt line.
Our SPI model leaves out the transfer time, the bits on the wires, the command, address and quad modes, and the interrupt lines.
In the student subsystems, we did not model the Leros processor of the DTU subsystem, its UART, GPIO and Ponte, or the analog block.
An access to a tie-off subsystem, which blocks forever in the RTL, stops the VP with a message.
The VP has no interrupts and no JTAG or debug module, because we load the program directly into memory.
Finally, a read of an unmapped controller register returns 0, while the RTL returns the value of the previous read.
In [doc/vp/decisions.md](../doc/vp/decisions.md) we give the complete list for each model.

We modelled some behaviour but did not test it with a timing benchmark:
misaligned data accesses and misaligned fetches of compressed instructions.
Since all our test programs match the RTL cycle for cycle, the main way the VP can be wrong is a program that uses a feature we did not model or did not test; `make -C vp check` detects such a difference as soon as a Questa reference of the program exists.

Our measurements also have limits. We only used the VP and the comparison scripts on Windows with MSYS2, the speed numbers come from a single laptop, and each Questa time comes from a single run, since one run takes up to an hour and a half.

## Further documentation

| File | Content |
|---|---|
| [doc/vp/recon.md](../doc/vp/recon.md) | The facts about the RTL that our models rely on: address map, reset, measured handshakes. |
| [doc/vp/decisions.md](../doc/vp/decisions.md) | The tool versions we used, our modelling decisions and what each model leaves out. |
| [doc/vp/benchmarks.md](../doc/vp/benchmarks.md) | The purpose and method of our timing microbenchmarks. |
| [doc/vp/speed.md](../doc/vp/speed.md) | All our speed measurements and how we made them. |
