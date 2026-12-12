CC       ?= gcc
AR       ?= ar
CFLAGS   ?= -std=c99 -Wall -Wextra -Werror -O2 -g
CPPFLAGS ?= -Isrc
DEPFLAGS := -MMD -MP
CURSES_LIBS := $(shell pkg-config --libs ncursesw 2>/dev/null || echo -lncursesw)

BUILD_DIR := build
OBJ_DIR   := $(BUILD_DIR)/obj
BIN_DIR   := $(BUILD_DIR)/bin
LIB       := $(BUILD_DIR)/libfepcore.a
TEST_BIN  := $(BIN_DIR)/fep_tests

CORE_SRCS := $(wildcard src/core/*.c)
HAL_SRCS  := $(wildcard src/hal/*.c)
TEST_SRCS := $(wildcard tests/*.c)
CORE_OBJS := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(CORE_SRCS))
HAL_OBJS  := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(HAL_SRCS))
TEST_OBJS := $(patsubst tests/%.c,$(OBJ_DIR)/tests/%.o,$(TEST_SRCS))
DEPS      := $(CORE_OBJS:.o=.d) $(HAL_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
TEST_HAL_OBJS := $(OBJ_DIR)/hal/demo_dict.o $(OBJ_DIR)/hal/session.o
DEMO_BIN  := $(BIN_DIR)/fep_demo
DEMO_OBJS := $(OBJ_DIR)/hal/demo.o $(OBJ_DIR)/hal/demo_dict.o \
             $(OBJ_DIR)/hal/term.o $(OBJ_DIR)/hal/skk_dict.o \
             $(OBJ_DIR)/hal/session.o $(OBJ_DIR)/hal/screen.o

.PHONY: all setup build test demo clean

all: build test

# Verify the toolchain and create the build tree. Does not install anything.
setup:
	@command -v $(CC) >/dev/null 2>&1 || { echo "error: C compiler '$(CC)' not found (run inside WSL2)"; exit 1; }
	@mkdir -p $(OBJ_DIR) $(BIN_DIR)
	@echo "setup ok: $$($(CC) --version | head -n 1)"

build: $(LIB)

$(LIB): $(CORE_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(OBJ_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ_DIR)/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(TEST_BIN): $(TEST_OBJS) $(TEST_HAL_OBJS) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(TEST_OBJS) $(TEST_HAL_OBJS) $(LIB) -o $@

test: $(TEST_BIN)
	./$(TEST_BIN)

demo: $(DEMO_BIN)
	@if [ -f dict/SKK-JISYO.L.utf8 ] && [ -f dict/SKK-JISYO.L.idx ]; then \
		FEP_DICT=dict/SKK-JISYO.L.utf8:dict/SKK-JISYO.L.idx ./$(DEMO_BIN); \
	else \
		echo "(dict/SKK-JISYO.L.* not found; using the demo-only dictionary)"; \
		./$(DEMO_BIN); \
	fi

$(DEMO_BIN): $(DEMO_OBJS) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEMO_OBJS) $(LIB) $(CURSES_LIBS) -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
