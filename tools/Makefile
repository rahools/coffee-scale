# Host tools. `make -C tools` builds bin/replay from the same scale_core sources the firmware uses.
CORE = ../firmware/components/scale_core
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11 -I$(CORE)/include

bin/replay: replay.c $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/include/*.h)
	@mkdir -p bin
	$(CC) $(CFLAGS) replay.c $(wildcard $(CORE)/src/*.c) -o $@

bin/ui_preview: ui_preview.c $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/include/*.h)
	@mkdir -p bin
	$(CC) $(CFLAGS) ui_preview.c $(wildcard $(CORE)/src/*.c) -o $@

bin/proto_dump: proto_dump.c $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/include/*.h)
	@mkdir -p bin
	$(CC) $(CFLAGS) proto_dump.c $(wildcard $(CORE)/src/*.c) -lm -o $@

test: bin/replay bin/ui_preview bin/proto_dump
	python3 -m unittest discover -s . -p "test_*.py" -v

clean:
	rm -rf bin
.PHONY: test clean
