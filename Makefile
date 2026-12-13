CC = cc
CFLAGS = -std=c11 -Wall -Wextra -O2
INCLUDES = -Isrc/btree

BTREE_SRC = src/btree/bmais.c src/btree/pilha.c
TEST_TMP = tests/tmp

.PHONY: all clean test

all: recovery

recovery: src/recovery/recovery.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

tests/gerar_arvore_teste: tests/gerar_arvore_teste.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

tests/test_btree_frame: tests/test_btree_frame.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

test: recovery tests/gerar_arvore_teste tests/test_btree_frame
	@mkdir -p $(TEST_TMP)
	./tests/gerar_arvore_teste $(TEST_TMP)/dados.bin $(TEST_TMP)/raiz.bin $(TEST_TMP)/esperado.yuv
	./recovery $(TEST_TMP)/dados.bin $(TEST_TMP)/saida.yuv $(TEST_TMP)/raiz.bin
	cmp $(TEST_TMP)/saida.yuv $(TEST_TMP)/esperado.yuv
	@echo "OK: recovery reproduziu os dados esperados."
	./tests/test_btree_frame $(TEST_TMP)/frame_dados.bin $(TEST_TMP)/frame_raiz.bin
	@rm -rf $(TEST_TMP)

clean:
	rm -f recovery player tests/gerar_arvore_teste tests/test_btree_frame
	rm -rf $(TEST_TMP)
