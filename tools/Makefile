# Host tools. `make -C tools` builds bin/replay from the same scale_core sources the firmware uses.
CORE = ../firmware/components/scale_core
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11 -I$(CORE)/include

bin/replay: replay.c $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/include/*.h)
	@mkdir -p bin
	$(CC) $(CFLAGS) replay.c $(wildcard $(CORE)/src/*.c) -o $@

test: bin/replay
	python3 -m unittest discover -s . -p "test_*.py" -v

clean:
	rm -rf bin
.PHONY: test clean
