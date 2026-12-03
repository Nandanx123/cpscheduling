CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
INCLUDES = -Ibackend
CORE = backend/process.c backend/queue.c backend/scheduler.c backend/dsa.c backend/memory.c
EXE =
SOCKET_LIB =
STATIC_FLAGS =
ifeq ($(OS),Windows_NT)
EXE = .exe
SOCKET_LIB = -lws2_32
STATIC_FLAGS = -static
endif

.PHONY: all test clean
all: build/schedulx$(EXE) build/test_scheduler$(EXE) build/test_process$(EXE) build/test_dsa$(EXE) build/test_memory$(EXE)

build:
	mkdir -p build

build/schedulx$(EXE): backend/main.c backend/server.c $(CORE) | build
	$(CC) $(STATIC_FLAGS) $(CFLAGS) $(INCLUDES) $^ -o $@ $(SOCKET_LIB)

build/test_scheduler$(EXE): $(CORE) tests/test_scheduler.c | build
	$(CC) $(STATIC_FLAGS) $(CFLAGS) $(INCLUDES) $^ -o $@ -lm

build/test_process$(EXE): backend/process.c tests/test_process.c | build
	$(CC) $(STATIC_FLAGS) $(CFLAGS) $(INCLUDES) $^ -o $@

build/test_dsa$(EXE): backend/dsa.c tests/test_dsa.c | build
	$(CC) $(STATIC_FLAGS) $(CFLAGS) $(INCLUDES) $^ -o $@

build/test_memory$(EXE): backend/memory.c tests/test_memory.c | build
	$(CC) $(STATIC_FLAGS) $(CFLAGS) $(INCLUDES) $^ -o $@

test: all
	./build/test_process$(EXE)
	./build/test_scheduler$(EXE)
	./build/test_dsa$(EXE)
	./build/test_memory$(EXE)

clean:
	rm -rf build
