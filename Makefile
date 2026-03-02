CC = gcc
CFLAGS = -O3 -Wall -Wextra -Iincludes
CORE_SRC = core/breadboard.c core/compiler.c core/linker.c core/primitives.c
POWERSHELL = powershell -NoProfile -ExecutionPolicy Bypass

.PHONY: all clean bench_full verify_canon verify_scope install_hooks

all: bin/validator bin/oscillator bin/benchmark bin/iscas_runner

bin/validator: tests/primitive_validator.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/oscillator: tests/oscillator_test.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/benchmark: tests/benchmark.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@

bin/iscas_runner: tests/iscas_runner.c tools/iscas_parser.c $(CORE_SRC)
	$(CC) $(CFLAGS) $^ -o $@ -lpsapi

verify_canon:
	@$(POWERSHELL) -File tools/verify_canon.ps1

verify_scope:
	@$(POWERSHELL) -File tools/verify_canon.ps1 -Quiet

install_hooks:
	@$(POWERSHELL) -File tools/install_hooks.ps1

bench_full: bin/iscas_runner
	@curl -L -s https://raw.githubusercontent.com/ispras/hdl-benchmarks/master/iscas85/bench/c432.bench -o tests\c432.tmp.bench
	@curl -L -s https://raw.githubusercontent.com/ispras/hdl-benchmarks/master/iscas89/bench/s27.bench -o tests\s27.tmp.bench
	@bin\iscas_runner.exe tests\c432.tmp.bench
	@bin\iscas_runner.exe tests\s27.tmp.bench
	@del tests\c432.tmp.bench tests\s27.tmp.bench

clean:
	del /Q bin\*.exe
