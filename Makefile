# ReSettlered IV: Die Siedler IV Gold recompilation.
#
#   make GAME=/path/to/settlers4    translate the modules of that copy and build
#   make run GAME=/path/to/settlers4
#
# GAME is the game's install folder (the one holding Exe/, Gfx/, Snd/, ...).
# Nothing from it is part of this repository. Paths with spaces do not work
# with make: point a junction or symlink without spaces at the game (orig/).
#
# config/modules.json lists the modules to translate. The binary holds the
# code of exactly those files; the runtime refuses others (sha256).

GAME ?= orig
GEN ?= gen
BUILD ?= build
BIN := $(BUILD)/resettlered4

CC ?= cc
OPT ?= -O2
# Generated code: tens of thousands of functions, so a lighter optimisation
# keeps the build time sane.
GEN_OPT ?= -O1
CFLAGS ?= -g
CFLAGS += -std=gnu11 -fno-strict-aliasing -fwrapv -MMD -MP
WARN := -Wall -Wextra -Wno-unused-parameter
GEN_WARN := -w

ifneq ($(findstring mingw,$(shell $(CC) -dumpmachine 2>/dev/null)),)
WINDOWS := 1
EXE := .exe
# C99 printf (%zu) instead of msvcrt's
CFLAGS += -D__USE_MINGW_ANSI_STDIO=1
BIN := $(BIN).exe
endif

# ---- recompiler ----
RECOMP := $(BUILD)/recomp/recomp$(EXE)
RC_SRCS := $(wildcard recomp/*.c) common/pe.c common/sha256.c
RC_OBJS := $(RC_SRCS:%.c=$(BUILD)/rc/%.o)
CS_OBJS := $(patsubst %.c,$(BUILD)/%.o,$(wildcard third_party/capstone/*.c third_party/capstone/arch/X86/*.c))
CS_FLAGS := -DCAPSTONE_HAS_X86 -DCAPSTONE_USE_SYS_DYN_MEM -Ithird_party/capstone/include

# ---- runtime ----
RT_SRCS := $(wildcard runtime/*.c runtime/win32/*.c) common/pe.c common/sha256.c
ifdef WINDOWS
RT_SRCS := $(filter-out runtime/host_posix.c,$(RT_SRCS))
LIBS :=
else
RT_SRCS := $(filter-out runtime/host_win32.c,$(RT_SRCS))
LIBS := -lm -lpthread
endif
RT_OBJS := $(RT_SRCS:%.c=$(BUILD)/rt/%.o)
RT_CFLAGS := -Iruntime -Icommon

GEN_SRCS := $(wildcard $(GEN)/*.c)
GEN_OBJS := $(GEN_SRCS:$(GEN)/%.c=$(BUILD)/gen/%.o)
GEN_STAMP := $(GEN)/.stamp

.PHONY: all recomp run clean clean-gen
all: $(RECOMP)
	@$(MAKE) --no-print-directory $(GEN_STAMP)
	@$(MAKE) --no-print-directory $(BIN)

recomp: $(RECOMP)

# The recompiler reads the game; a new recompiler or config means new code.
$(GEN_STAMP): $(RECOMP) $(wildcard config/*.json)
	$(RECOMP) $(GAME) $(GEN) config
	@touch $@

$(RECOMP): $(RC_OBJS) $(CS_OBJS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/rc/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) $(WARN) $(CS_FLAGS) -c -o $@ $<

$(BUILD)/third_party/%.o: third_party/%.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) -w $(CS_FLAGS) -Ithird_party/capstone -c -o $@ $<

$(BIN): $(RT_OBJS) $(GEN_OBJS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

$(BUILD)/rt/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(OPT) $(CFLAGS) $(WARN) $(RT_CFLAGS) -c -o $@ $<

$(BUILD)/gen/%.o: $(GEN)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(GEN_OPT) $(CFLAGS) $(GEN_WARN) $(RT_CFLAGS) -I$(GEN) -c -o $@ $<

run: all
	$(BIN) -g $(GAME)

clean:
	rm -rf $(BUILD)

clean-gen:
	rm -rf $(GEN)

-include $(RC_OBJS:.o=.d) $(RT_OBJS:.o=.d) $(GEN_OBJS:.o=.d)
