# asciiGame — build with `make`, run with `./run.sh`
# Requires: a C11 compiler and SDL2 development files (Debian/Ubuntu: libsdl2-dev, macOS: brew install sdl2).

CC      ?= cc
SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null || pkg-config --cflags sdl2)
SDL_LIBS   := $(shell sdl2-config --libs 2>/dev/null || pkg-config --libs sdl2)

CFLAGS  ?= -O2 -g
CFLAGS  += -std=c11 -Wall -Wextra -Wpedantic -Wno-overlength-strings $(SDL_CFLAGS) -MMD -MP
LDLIBS  += $(SDL_LIBS) -lm

BUILD   := build
TARGET  := $(BUILD)/asciigame
SRCS    := $(shell find src -name '*.c')
OBJS    := $(SRCS:%.c=$(BUILD)/%.o)

# Tile/entity registry: data/registry/*.csv -> build/gen/*.def (tools/csv2def.c)
GEN      := $(BUILD)/gen
REGISTRY := $(wildcard data/registry/*.csv)
GENFILES := $(GEN)/terrain.def $(GEN)/terrain_layers.h $(GEN)/entities.def $(GEN)/variants.def $(GEN)/spawns.def
CSV2DEF  := $(BUILD)/csv2def
CFLAGS  += -I$(GEN)

.PHONY: all clean run check test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: %.c | $(GENFILES)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(CSV2DEF): tools/csv2def.c
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -O2 -Wall -Wextra -o $@ $<

$(GEN)/.stamp: $(CSV2DEF) $(REGISTRY)
	@mkdir -p $(GEN)
	$(CSV2DEF) data/registry $(GEN)
	@touch $@

$(GENFILES): $(GEN)/.stamp ;

run: $(TARGET)
	./$(TARGET)

check: $(TARGET)
	./$(TARGET) --check

test: $(TARGET)
	sh tests/run_tests.sh

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
