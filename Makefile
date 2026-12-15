QCC ?= qcc
QNX_VARIANT ?= gcc_ntox86_64
HOST_CC ?= cc
INCLUDES = -Iembedded/include -Iqnx
WARNINGS = -Wall -Wextra -Wpedantic -Werror
QNX_CFLAGS = -std=c11 -D_QNX_SOURCE -O2 -g $(WARNINGS)
HOST_CFLAGS = -std=c11 -O2 -g $(WARNINGS)
COMMON = qnx/protocol.c embedded/src/simulator.c embedded/src/detector.c
HEADERS = qnx/protocol.h qnx/runtime.h embedded/include/dewateriq.h

.PHONY: all host-test host-sanitize clean
all: build/qnx/diq_monitor build/qnx/diq_acquire build/qnx/dewateriq_sim

build/qnx/diq_monitor: qnx/monitor.c $(COMMON) $(HEADERS)
	mkdir -p build/qnx
	$(QCC) -V$(QNX_VARIANT) $(QNX_CFLAGS) $(INCLUDES) -o $@ qnx/monitor.c $(COMMON) -lm

build/qnx/diq_acquire: qnx/acquire.c $(COMMON) $(HEADERS) embedded/src/telemetry.c
	mkdir -p build/qnx
	$(QCC) -V$(QNX_VARIANT) $(QNX_CFLAGS) $(INCLUDES) -o $@ qnx/acquire.c $(COMMON) embedded/src/telemetry.c -lm

build/qnx/dewateriq_sim: embedded/src/main.c $(COMMON) embedded/src/telemetry.c embedded/include/dewateriq.h
	mkdir -p build/qnx
	$(QCC) -V$(QNX_VARIANT) $(QNX_CFLAGS) $(INCLUDES) -o $@ embedded/src/main.c embedded/src/simulator.c embedded/src/detector.c embedded/src/telemetry.c -lm

build/host/test_protocol: tests/test_protocol.c $(COMMON) qnx/protocol.h embedded/include/dewateriq.h
	mkdir -p build/host
	$(HOST_CC) $(HOST_CFLAGS) $(INCLUDES) -o $@ tests/test_protocol.c $(COMMON) -lm

host-test: build/host/test_protocol
	./build/host/test_protocol

build/host/test_protocol_sanitize: tests/test_protocol.c $(COMMON) qnx/protocol.h embedded/include/dewateriq.h
	mkdir -p build/host
	$(HOST_CC) -std=c11 -O1 -g $(WARNINGS) -fsanitize=address,undefined -fno-omit-frame-pointer $(INCLUDES) -o $@ tests/test_protocol.c $(COMMON) -lm

host-sanitize: build/host/test_protocol_sanitize
	./build/host/test_protocol_sanitize

clean:
	rm -rf build
