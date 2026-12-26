# Simulation speed: VP vs Questa

## Setup

All measurements were made on a laptop with this configuration: 
- an Intel Core i7-1260P
- 16 GB of RAM
- Windows 11.
The VP uses SystemC 3.0.3 and Verilator 5.054 from MSYS2 UCRT64. It is built by `vp/benchmark/Makefile` with `-O2`.
This build is just the normal VP plus a timer around the simulation.
The RTL reference runs on Questa Altera Starter FPGA Edition 2025.2.

The Ibex instruction tracer writes one line per executed instruction to a log file.
Questa always writes this trace, so the VP was measured both with the tracer on and with it off
(`+ibex_tracer_enable=0`).

## Whole run

The first measurement runs each timing microbenchmark to completion, until it writes its exit code.
For the VP, the time is measured around the simulation after reset, and the table gives the median of 5 runs.
For Questa, the time is the `Elapsed` value in the log of the `make -C vp ref` run that produced the reference.
Each benchmark ran only once on Questa, since one run takes about an hour.

| Benchmark | Simulated cycles | Questa wall | VP wall (tracer on) | VP wall (tracer off) | Speed-up (tracer on) |
|---|---|---|---|---|---|
| alu    | 460 808 | 2276 s | 1.134 s | 0.772 s | ≈ 2000× |
| branch | 548 667 | 3874 s | 1.463 s | 0.972 s | ≈ 2650× |
| dmem   | 512 402 | 3582 s | 1.428 s | 0.959 s | ≈ 2500× |
| imem   | 376 944 | 3134 s | 1.048 s | 0.691 s | ≈ 3000× |
| periph | 924 677 | 4852 s | 2.670 s | 1.739 s | ≈ 1800× |
| mix    | 700 514 | 2467 s | 2.066 s | 1.368 s | ≈ 1200× |

The VP simulates between 340 000 and 410 000 cycles per second with the tracer on, and between 510 000 and 600 000 with it off.
The rate changes little from one benchmark to another, even though they access different parts of the bus.
This suggests that most of the VP's time is spent in the Verilated Ibex rather than in the TLM models of the memories,
the arbiter and the peripherals.
Writing the trace takes about a third of the VP's time.

These speed-ups overstate the real difference between the two simulators.
Before the program starts, Questa simulates about 10 ms of reset and program loading over JTAG,
and while the program runs it also simulates the time the UART takes to send each character.
The VP skips both. So the table compares the time to run the same program, not the time to simulate the same number of cycles.
The next section measures the latter.

## Simulation rate

To measure how many cycles per second each simulator executes, without the start-up and UART costs,
`sw/vp_benchmark` was built twice: once with `BENCH_ITERATIONS` set to 100 and once with 300.
Both versions run the same start-up, print the same kind of output and end the same way.
The only difference is 200 extra iterations of the main loop.
Subtracting the shorter run from the longer one therefore cancels everything except those iterations:

rate = (cycles₃₀₀ − cycles₁₀₀) / (wall₃₀₀ − wall₁₀₀)

Both simulators print the same checksums (`399b4d53` for 100 iterations, `ec24f5b3` for 300).
The cycle counts come from the VP. The Questa log confirms them:
the 200 extra iterations take 3.467 ms of simulated time, which is 346 700 cycles at the 10 ns clock period.
As before, the VP values are medians of 5 runs and the Questa values come from a single run.

|                     | 100 iterations | 300 iterations | Difference |
|---------------------|---------|---------|-----------|
| Cycles              | 252 399 | 599 117 | 346 718   |
| VP wall, tracer on  | 0.860 s | 2.178 s | 1.318 s   |
| VP wall, tracer off | 0.558 s | 1.314 s | 0.756 s   |
| Questa wall         | 1153 s  | 1834 s  | 681 s     |

| Simulator           | Rate             | Speed-up |
|---------------------|------------------|----------|
| Questa              | 510 cycles/s     | 1×       |
| VP, tracer on       | 263 k cycles/s   | ≈ 520×   |
| VP, tracer off      | 459 k cycles/s   | ≈ 900×   |

Questa also writes the instruction trace, so the fair comparison is with the VP's tracer on.
On that basis, the VP is about 520 times faster than Questa.
It is about 900 times faster when the trace is not needed.

The VP's rate here is a little lower than in the microbenchmarks.
The main loop of `vp_benchmark` loads and stores a data word in every iteration, and each of these accesses is a TLM transaction through the arbiter and the SRAM model,
which costs more to simulate than an instruction that stays inside Ibex.

## Build options

To see whether the VP could be made faster without changing its code, the speed build was compiled in three ways
and measured with the same two-length method as above, all in one session:
the default `-O2`, `-O3`, and `-O3` with Verilator's `--x-initial fast`
(uninitialized signals start at zero instead of a random value).
Every build printed the same checksums and cycle counts as Questa.

| Build                      | Rate, tracer on | Rate, tracer off |
|----------------------------|-----------------|------------------|
| `-O2` (default)            | 335 k cycles/s  | 497 k cycles/s   |
| `-O2`, `--threads 2`       | 300 k cycles/s  | 486 k cycles/s   |
| `-O3`                      | 232 k cycles/s  | 557 k cycles/s   |
| `-O3`, `--x-initial fast`  | 346 k cycles/s  | 499 k cycles/s   |

None of the options gives a clear gain.
The `-O3` build is the slowest with the tracer on and the fastest with it off,
which shows that the differences come from measurement noise rather than from the options.
This is expected: Verilator already generates optimized C++,
and `--x-initial` only affects the values signals have at the start of the simulation, not the work done in each cycle.
The VP is therefore kept at `-O2`.

Verilator's `--threads 2` was measured in a separate session against a fresh `-O2` build (307 k and 495 k cycles/s).
It simulates cycles at the same rate, within 2 %, and adds a fixed cost of about 0.1 s per run, probably to start the extra thread.
Multithreading splits the evaluation of the design at each clock edge between cores,
but Ibex is too small for this to pay off, and SystemC and the TLM models run on a single thread anyway.

The `-O2` rates here are 10 to 25 % higher than in the previous section, for the same program and the same build options.
The measurements were made on a laptop on different days,
and its speed varies with temperature and power settings,
so the rates in this document should be read as accurate to about 25 %.

The project proposal expected the VP to simulate 100 000 to 200 000 cycles per second; the measured 263 000 to 459 000 cycles per second is above that range.
The level of detail of the TLM models has little effect on this speed: the rate changes little between benchmarks that access different models, and adding the GPIO, SPI and student subsystem models did not slow the VP down, so most of the simulation time is spent in the Verilated Ibex.