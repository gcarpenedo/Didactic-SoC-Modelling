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

All VP measurements were made in one session on 26 December 2026, with the VP that includes the GPIO, SPI and student subsystem models.
The 5 runs of each measurement differed by about 5 %, but measurements made on other days differed by up to 25 %,
because the laptop's speed depends on its temperature and power settings.
The rates should therefore be read as accurate to about 25 %.
The Questa measurements were made on 19 and 20 December 2026. The RTL and the testbench have not changed since.

## Whole run

The first measurement runs each timing microbenchmark to completion, until it writes its exit code.
For the VP, the time is measured around the simulation after reset, and the table gives the median of 5 runs.
For Questa, the time is the `Elapsed` value in the log of the `make -C vp ref` run that produced the reference.
Each benchmark ran only once on Questa, since one run takes about an hour.

| Benchmark | Simulated cycles | Questa wall | VP wall (tracer on) | VP wall (tracer off) | Speed-up (tracer on) |
|---|---|---|---|---|---|
| alu    | 460 808 | 2276 s | 1.357 s | 0.881 s | ≈ 1700× |
| branch | 548 667 | 3874 s | 1.558 s | 1.055 s | ≈ 2500× |
| dmem   | 512 402 | 3582 s | 1.467 s | 0.965 s | ≈ 2400× |
| imem   | 376 944 | 3134 s | 1.079 s | 0.723 s | ≈ 2900× |
| periph | 924 677 | 4852 s | 2.642 s | 1.755 s | ≈ 1800× |
| mix    | 700 514 | 2467 s | 1.985 s | 1.321 s | ≈ 1200× |

The VP simulates between 340 000 and 353 000 cycles per second with the tracer on, and between 520 000 and 531 000 with it off.
The rate is almost the same for every benchmark, even though they access different parts of the bus.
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
| VP wall, tracer on  | 0.784 s | 1.839 s | 1.055 s   |
| VP wall, tracer off | 0.497 s | 1.171 s | 0.674 s   |
| Questa wall         | 1153 s  | 1834 s  | 681 s     |

| Simulator           | Rate             | Speed-up |
|---------------------|------------------|----------|
| Questa              | 510 cycles/s     | 1×       |
| VP, tracer on       | 329 k cycles/s   | ≈ 650×   |
| VP, tracer off      | 514 k cycles/s   | ≈ 1000×  |

Questa also writes the instruction trace, so the fair comparison is with the VP's tracer on.
On that basis, the VP is about 650 times faster than Questa.
It is about 1000 times faster when the trace is not needed.

The VP's rate here is slightly lower than in the microbenchmarks.
The main loop of `vp_benchmark` loads and stores a data word in every iteration, and each of these accesses is a TLM transaction through the arbiter and the SRAM model,
which costs more to simulate than an instruction that stays inside Ibex.

## Build options

To see whether the VP could be made faster without changing its code, the speed build was compiled in four ways
and measured with the same two-length method as above, in the same session:
the default `-O2`, `-O3`, `-O3` with Verilator's `--x-initial fast`
(uninitialized signals start at zero instead of a random value),
and `-O2` with Verilator's `--threads 2`.
Every build printed the same checksums and cycle counts as Questa.

| Build                      | Rate, tracer on | Rate, tracer off |
|----------------------------|-----------------|------------------|
| `-O2` (default)            | 329 k cycles/s  | 514 k cycles/s   |
| `-O3`                      | 332 k cycles/s  | 520 k cycles/s   |
| `-O3`, `--x-initial fast`  | 335 k cycles/s  | 518 k cycles/s   |
| `-O2`, `--threads 2`       | 301 k cycles/s  | 453 k cycles/s   |

`-O3` and `--x-initial fast` are at most 2 % faster than `-O2`, which is within the measurement noise.
This is expected: Verilator already generates optimized C++,
and `--x-initial` only affects the values signals have at the start of the simulation, not the work done in each cycle.

`--threads 2` makes the VP about 10 % slower.
Multithreading splits the evaluation of the design at each clock edge between cores,
but Ibex is too small for this to pay off: the cores spend more time synchronizing than they save.
In addition, SystemC and the TLM models run on a single thread anyway.

The VP is therefore kept at `-O2` with a single thread.

## Summary

The project proposal expected the VP to simulate 100 000 to 200 000 cycles per second; the measured 329 000 to 514 000 cycles per second is above that range.
The level of detail of the TLM models has little effect on this speed: the rate is almost the same for benchmarks that access different models,
and the VP with the GPIO, SPI and student subsystem models was not slower than the earlier VP without them,
so most of the simulation time is spent in the Verilated Ibex.