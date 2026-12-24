CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror -I..
# cJSON comes from ESP-IDF
IDF_PATH ?= $(HOME)/esp/v5.5.6/esp-idf
CJSON = $(IDF_PATH)/components/json/cJSON

test: test_psu_logic test_mcp_rpc
	./test_psu_logic
	./test_mcp_rpc

test_psu_logic: test_psu_logic.c ../psu_logic.c ../psu_logic.h
	$(CC) $(CFLAGS) -o $@ test_psu_logic.c ../psu_logic.c

test_mcp_rpc: test_mcp_rpc.c ../mcp_rpc.c ../mcp_rpc.h
	$(CC) $(CFLAGS) -fsanitize=address,undefined -isystem $(CJSON) -o $@ test_mcp_rpc.c ../mcp_rpc.c $(CJSON)/cJSON.c -lm

clean:
	rm -f test_psu_logic test_mcp_rpc

.PHONY: test clean
