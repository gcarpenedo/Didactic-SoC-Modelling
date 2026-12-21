# Speed measurements. Builds vp/benchmark/main.cpp; the VP itself (vp/src/) is not touched.
#   make -C vp/benchmark VARIANT=base
#   make -C vp/benchmark VARIANT=o3   OPT=-O3
#   make -C vp/benchmark VARIANT=thr4 VFLAGS="--threads 4"
#   make -C vp/benchmark run VARIANT=base HEX=vp/ref/hello/program.hex

BENCH_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
VP_DIR    := $(abspath $(BENCH_DIR)/..)
ROOT      := $(abspath $(VP_DIR)/..)

VARIANT   ?= base
BUILD_DIR := $(ROOT)/build/vp/bench/$(VARIANT)
OBJ_DIR   := $(BUILD_DIR)

FLIST     := $(VP_DIR)/verilate/ibex.flist
TOP       ?= ibex_top_tracing
OPT       ?= -O2
VFLAGS    ?=
EXE_NAME  := bench
EXE       := $(OBJ_DIR)/$(EXE_NAME)$(if $(filter Windows_NT,$(OS)),.exe)

SRCS      := $(BENCH_DIR)/main.cpp
HDRS      := $(wildcard $(VP_DIR)/src/*.h   $(VP_DIR)/src/*/*.h)

# SystemC from the MSYS2 package, unless already set in the environment
export SYSTEMC_INCLUDE ?= $(MINGW_PREFIX)/include
export SYSTEMC_LIBDIR  ?= $(MINGW_PREFIX)/lib

VERILATOR       ?= verilator
VERILATOR_FLAGS := --sc --exe --build -j 0 -Wno-fatal \
                   --top-module $(TOP) --Mdir $(OBJ_DIR) -o $(EXE_NAME) \
                   -CFLAGS -I$(VP_DIR)/src -CFLAGS -DVP_TOP_$(TOP) \
                   $(VFLAGS)

# make -C vp/benchmark run HEX=vp/ref/hello/program.hex ARGS="1000 +ibex_tracer_enable=0"
HEX  ?= vp/ref/hello/program.hex
ARGS ?=

.PHONY: all build run clean

all: build

build: $(EXE)

$(EXE): $(SRCS) $(HDRS) $(FLIST) $(BENCH_DIR)/Makefile
	@mkdir -p $(BUILD_DIR)
		$(VERILATOR) $(VERILATOR_FLAGS) -F $(FLIST) \
	  -CFLAGS $(OPT) -MAKEFLAGS OPT_FAST=$(OPT) -MAKEFLAGS OPT_GLOBAL=$(OPT) $(SRCS)
	@touch $@

run: $(EXE)
	cd $(BUILD_DIR) && $(EXE) $(ROOT)/$(HEX) $(ARGS)


clean:
	rm -rf $(BUILD_DIR)
