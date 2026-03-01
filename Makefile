CC = gcc
CFLAGS = -O3 -Wall -Wextra -Iincludes
CORE_SRC = core/breadboard.c core/compiler.c core/linker.c core/primitives.c

all: bin/validator bin/oscillator bin/benchmark bin/iscas_runner

bin/validator: tests/primitive_validator.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/oscillator: tests/oscillator_test.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/benchmark: tests/benchmark.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/iscas_runner: tests/iscas_runner.c tools/iscas_parser.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@ -lpsapi

bench_full: bin/iscas_runner
	@curl -L -s https://raw.githubusercontent.com/ispras/hdl-benchmarks/master/iscas85/bench/c432.bench -o c432.bench
	@curl -L -s https://raw.githubusercontent.com/ispras/hdl-benchmarks/master/iscas89/bench/s27.bench -o s27.bench
	@bin\iscas_runner.exe c432.bench
	@bin\iscas_runner.exe s27.bench
	@del c432.bench s27.bench

clean:
	del /Q bin\*.exe
