# Test suite for codexion. Independent from the project Makefile:
# it only uses the sources (../src, ../include) and the project binary.
#
#   make            build and run the default suite (args, behaviour,
#                   liveness x RUNS)
#   make liveness   only the liveness matrix (RUNS=20 for the full check)
#   make sanitize   ASan/LSan and TSan builds on representative scenarios
#   make clean      remove test builds

ROOT		= ..
BIN			= $(ROOT)/codexion
BUILD		= build
SRCS		= $(wildcard $(ROOT)/src/*.c $(ROOT)/src/*/*.c)
HDRS		= $(wildcard $(ROOT)/include/*.h)
SANFLAGS	= -Wall -Wextra -Werror -pthread -g -I$(ROOT)/include
RUNS		?= 5

all: test

test: bin
	@chmod +x *.sh
	./test_args.sh $(BIN)
	./test_behaviour.sh $(BIN)
	./liveness.sh $(BIN) $(RUNS)

liveness: bin
	@chmod +x *.sh
	./liveness.sh $(BIN) $(RUNS)

sanitize: $(BUILD)/codexion_asan $(BUILD)/codexion_tsan
	@chmod +x *.sh
	./sanitize.sh $(BUILD)/codexion_asan $(BUILD)/codexion_tsan

bin:
	$(MAKE) -C $(ROOT)

$(BUILD)/codexion_asan: $(SRCS) $(HDRS) | $(BUILD)
	cc $(SANFLAGS) -fsanitize=address,undefined $(SRCS) -o $@

$(BUILD)/codexion_tsan: $(SRCS) $(HDRS) | $(BUILD)
	cc $(SANFLAGS) -fsanitize=thread $(SRCS) -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)

.PHONY: all test liveness sanitize bin clean
