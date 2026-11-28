CC = cc
CFLAGS = -std=c11 -Wall -Wextra -O2
INCLUDES = -Isrc/btree

BTREE_SRC = src/btree/bmais.c src/btree/pilha.c

.PHONY: all clean

all: recovery

recovery: src/recovery/recovery.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

clean:
	rm -f recovery player
