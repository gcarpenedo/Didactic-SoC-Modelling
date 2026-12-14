# Build and run the virtual prototype. Use the MSYS2 UCRT64 terminal.
#
#   make -C vp          build (only what changed)
#   make -C vp run      build, then run; output files go to build/vp/
#   make -C vp clean    delete build/vp/
#
# Every .cpp under vp/src/ is compiled; headers are included relative to vp/src/.

VP_DIR    := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ROOT      := $(abspath $(VP_DIR)/..)
BUILD_DIR := $(ROOT)/build/vp
OBJ_DIR   := $(BUILD_DIR)/obj

FLIST     := $(VP_DIR)/verilate/ibex.flist
TOP       := ibex_top_tracing
EXE_NAME  := didactic_vp
EXE       := $(OBJ_DIR)/$(EXE_NAME)$(if $(filter Windows_NT,$(OS)),.exe)

SRCS      := $(wildcard $(VP_DIR)/src/*.cpp $(VP_DIR)/src/*/*.cpp)
HDRS      := $(wildcard $(VP_DIR)/src/*.h   $(VP_DIR)/src/*/*.h)

# SystemC from the MSYS2 package, unless already set in the environment
export SYSTEMC_INCLUDE ?= $(MINGW_PREFIX)/include
export SYSTEMC_LIBDIR  ?= $(MINGW_PREFIX)/lib

VERILATOR       ?= verilator
VERILATOR_FLAGS := --sc --exe --build -j 0 -Wno-fatal \
                   --top-module $(TOP) --Mdir $(OBJ_DIR) -o $(EXE_NAME) \
                   -CFLAGS -I$(VP_DIR)/src

# Arguments for the VP executable, e.g. make -C vp run RUN_ARGS="..."
RUN_ARGS ?=

.PHONY: all build run clean

all: build

build: $(EXE)

$(EXE): $(SRCS) $(HDRS) $(FLIST) $(VP_DIR)/Makefile
	@mkdir -p $(BUILD_DIR)
	$(VERILATOR) $(VERILATOR_FLAGS) -F $(FLIST) $(SRCS)

run: $(EXE)
	cd $(BUILD_DIR) && $(EXE) $(RUN_ARGS)

clean:
	rm -rf $(BUILD_DIR)
