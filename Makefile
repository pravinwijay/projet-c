CC      = clang
CFLAGS  = -I./include -std=c11 -Wall -Wextra -Werror -Wpedantic
DEBUG   = -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
RELEASE = -O3 -DNDEBUG

# Code commun aux deux implémentations
CORE = src/db.c src/value.c src/index_hash.c src/index_btree.c
HDRS = $(wildcard include/*.h)

# Chaque binaire existe en 2 variantes : _naive (liste chaînée) et _opt (tableau dynamique)
all: bin/demo_naive bin/demo_opt bin/test_naive bin/test_opt bin/bench_naive bin/bench_opt

bin/demo_%: src/main.c $(CORE) src/storage_%.c $(HDRS) | bin
	$(CC) $(CFLAGS) $(DEBUG) -o $@ src/main.c $(CORE) src/storage_$*.c

bin/test_%: tests/test_db.c $(CORE) src/storage_%.c $(HDRS) | bin
	$(CC) $(CFLAGS) $(DEBUG) -o $@ tests/test_db.c $(CORE) src/storage_$*.c

# Benchmarks : -O3, sans sanitizers
bin/bench_%: bench/bench.c $(CORE) src/storage_%.c $(HDRS) | bin
	$(CC) $(CFLAGS) $(RELEASE) -o $@ bench/bench.c $(CORE) src/storage_$*.c

bin:
	mkdir -p bin

demo: bin/demo_opt
	./bin/demo_opt

test: bin/test_naive bin/test_opt
	./bin/test_naive
	./bin/test_opt

bench: bin/bench_naive bin/bench_opt
	./bench/run_bench.sh

clean:
	rm -rf bin obj

.PHONY: all demo test bench clean
