CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror -I..

test: test_psu_logic
	./test_psu_logic

test_psu_logic: test_psu_logic.c ../psu_logic.c ../psu_logic.h
	$(CC) $(CFLAGS) -o $@ test_psu_logic.c ../psu_logic.c

clean:
	rm -f test_psu_logic

.PHONY: test clean
