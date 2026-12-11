CC ?= gcc
test: test_swr_logic
	./test_swr_logic
test_swr_logic: test_swr_logic.c ../swr_logic.c ../swr_logic.h
	$(CC) -std=c99 -Wall -Wextra -O1 -o $@ test_swr_logic.c ../swr_logic.c -lm
clean:
	rm -f test_swr_logic
.PHONY: test clean
