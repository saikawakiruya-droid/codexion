# Test suite for codexion. Independent from the project Makefile:
# it only uses the sources (../src, ../include) and the project binary.
# The test programs are written in C and built into build/.
#
#   make            build and run the default suite (args, behaviour,
#                   edge, liveness x RUNS, default 3)
#   make liveness   only the liveness matrix (RUNS=20 for the full check)
#   make sanitize   ASan/LSan/UBSan and TSan builds on representative
#                   scenarios
#   make clean      remove test builds

ROOT		= ..
BIN			= $(ROOT)/codexion
BUILD		= build
SRCS		= $(ROOT)/main.c $(wildcard $(ROOT)/src/*/*.c)
HDRS		= $(wildcard $(ROOT)/include/*.h)
SANFLAGS	= -Wall -Wextra -Werror -pthread -g -I$(ROOT)/include
TCFLAGS		= -Wall -Wextra -Werror -std=gnu11 -O1
RUNS		?= 3

COMMON		= harness.c check_log.c
TESTS		= test_args test_behaviour test_edge test_liveness test_sanitize
TBINS		= $(addprefix $(BUILD)/, $(TESTS))

all: test

test: bin $(TBINS)
	$(BUILD)/test_args $(BIN)
	$(BUILD)/test_behaviour $(BIN)
	$(BUILD)/test_edge $(BIN)
	$(BUILD)/test_liveness $(BIN) $(RUNS)

liveness: bin $(BUILD)/test_liveness
	$(BUILD)/test_liveness $(BIN) $(RUNS)

sanitize: $(BUILD)/codexion_asan $(BUILD)/codexion_tsan $(BUILD)/test_sanitize
	$(BUILD)/test_sanitize $(BUILD)/codexion_asan $(BUILD)/codexion_tsan

bin:
	$(MAKE) -C $(ROOT)

$(BUILD)/%: %.c $(COMMON) harness.h | $(BUILD)
	cc $(TCFLAGS) $< $(COMMON) -o $@

$(BUILD)/codexion_asan: $(SRCS) $(HDRS) | $(BUILD)
	cc $(SANFLAGS) -fsanitize=address,undefined $(SRCS) -o $@

$(BUILD)/codexion_tsan: $(SRCS) $(HDRS) | $(BUILD)
	cc $(SANFLAGS) -fsanitize=thread $(SRCS) -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)

.PHONY: all test liveness sanitize bin clean
