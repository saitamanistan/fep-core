CC       ?= gcc
AR       ?= ar
CFLAGS   ?= -std=c99 -Wall -Wextra -Werror -O2 -g
CPPFLAGS ?= -Isrc
DEPFLAGS := -MMD -MP
PYTHON   ?= python3
CURL     ?= curl
CURSES_LIBS := $(shell pkg-config --libs ncursesw 2>/dev/null || echo -lncursesw)

BUILD_DIR := build
OBJ_DIR   := $(BUILD_DIR)/obj
BIN_DIR   := $(BUILD_DIR)/bin
LIB       := $(BUILD_DIR)/libfepcore.a
TEST_BIN  := $(BIN_DIR)/fep_tests

DICT_DIR  := dict
SKK_BASE  := https://raw.githubusercontent.com/tats/skkdic/master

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

.PHONY: all setup build test demo dict clean

all: build test

# Verify the toolchain, create the build tree, and prepare the dictionaries.
# The first run downloads SKK-JISYO.L and SKK-JISYO.edict (~5 MB).
setup:
	@command -v $(CC) >/dev/null 2>&1 || { echo "error: C compiler '$(CC)' not found (run inside WSL2)"; exit 1; }
	@command -v $(PYTHON) >/dev/null 2>&1 || { echo "error: $(PYTHON) not found"; exit 1; }
	@mkdir -p $(OBJ_DIR) $(BIN_DIR)
	@echo "setup ok: $$($(CC) --version | head -n 1)"
	@$(MAKE) --no-print-directory dict

# Dictionary pipeline: download -> UTF-8 -> merge -> index.
dict: $(DICT_DIR)/SKK-JISYO.all.idx

$(DICT_DIR)/SKK-JISYO.L.euc:
	@mkdir -p $(DICT_DIR)
	$(CURL) -fsSL $(SKK_BASE)/SKK-JISYO.L -o $@

$(DICT_DIR)/SKK-JISYO.edict.euc:
	@mkdir -p $(DICT_DIR)
	$(CURL) -fsSL $(SKK_BASE)/SKK-JISYO.edict -o $@

$(DICT_DIR)/%.utf8: $(DICT_DIR)/%.euc tools/prepare_skk.py
	$(PYTHON) tools/prepare_skk.py $< $@

$(DICT_DIR)/SKK-JISYO.all.utf8: $(DICT_DIR)/SKK-JISYO.L.utf8 \
                                $(DICT_DIR)/SKK-JISYO.edict.utf8 \
                                tools/merge_skk.py
	$(PYTHON) tools/merge_skk.py $@ $(DICT_DIR)/SKK-JISYO.L.utf8 \
		$(DICT_DIR)/SKK-JISYO.edict.utf8

$(DICT_DIR)/SKK-JISYO.all.idx: $(DICT_DIR)/SKK-JISYO.all.utf8 \
                               tools/build_skk_index.py
	$(PYTHON) tools/build_skk_index.py $< $@ --block-lines 128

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
	@if [ -f $(DICT_DIR)/SKK-JISYO.all.utf8 ] && [ -f $(DICT_DIR)/SKK-JISYO.all.idx ]; then \
		FEP_DICT=$(DICT_DIR)/SKK-JISYO.all.utf8:$(DICT_DIR)/SKK-JISYO.all.idx ./$(DEMO_BIN); \
	else \
		echo "(dictionary not found; run 'make setup' or using the demo-only dictionary)"; \
		./$(DEMO_BIN); \
	fi

$(DEMO_BIN): $(DEMO_OBJS) $(LIB)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEMO_OBJS) $(LIB) $(CURSES_LIBS) -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
