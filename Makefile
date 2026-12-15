ifeq ($(OS),Windows_NT)
  ifeq ($(origin CC),default)
    CC = gcc
  endif
  SDL2_WIN_LIBS = -lmingw32 -lSDL2main -lSDL2
else
  ifeq ($(origin CC),default)
    CC = cc
  endif
  SDL2_WIN_LIBS = -lSDL2
endif

CFLAGS = -std=c11 -Wall -Wextra -O2
INCLUDES = -Isrc/btree -Isrc/player

ifdef SDL2_DIR
  SDL2_CFLAGS = -I$(SDL2_DIR)/include -I$(SDL2_DIR)/include/SDL2
  SDL2_LIBS   = -L$(SDL2_DIR)/lib $(SDL2_WIN_LIBS)
else
  SDL2_CFLAGS ?= $(shell sdl2-config --cflags 2>/dev/null || pkg-config --cflags sdl2 2>/dev/null)
  SDL2_LIBS   ?= $(shell sdl2-config --libs 2>/dev/null || pkg-config --libs sdl2 2>/dev/null)
endif

BTREE_SRC = src/btree/bmais.c src/btree/pilha.c
PLAYER_SRC = src/player/player.c src/player/sdl_video.c src/player/frame_cache.c src/player/osd.c src/player/yuv_filters.c
TEST_TMP = tests/tmp

.PHONY: all clean test

all: recovery player

recovery: src/recovery/recovery.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

player: $(PLAYER_SRC) $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(SDL2_CFLAGS) -o $@ $^ $(SDL2_LIBS)

tests/gerar_arvore_teste: tests/gerar_arvore_teste.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

tests/test_btree_frame: tests/test_btree_frame.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

tests/test_frame_cache: tests/test_frame_cache.c src/player/frame_cache.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

tests/test_osd: tests/test_osd.c src/player/osd.c src/player/sdl_video.c $(BTREE_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $(SDL2_CFLAGS) -o $@ $^ $(SDL2_LIBS)

tests/test_yuv_filters: tests/test_yuv_filters.c src/player/yuv_filters.c
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $^

test: recovery tests/gerar_arvore_teste tests/test_btree_frame tests/test_frame_cache tests/test_osd tests/test_yuv_filters
	@mkdir -p $(TEST_TMP)
	./tests/gerar_arvore_teste $(TEST_TMP)/dados.bin $(TEST_TMP)/raiz.bin $(TEST_TMP)/esperado.yuv
	./recovery $(TEST_TMP)/dados.bin $(TEST_TMP)/saida.yuv $(TEST_TMP)/raiz.bin
	cmp $(TEST_TMP)/saida.yuv $(TEST_TMP)/esperado.yuv
	@echo "OK: recovery reproduziu os dados esperados."
	./tests/test_btree_frame $(TEST_TMP)/frame_dados.bin $(TEST_TMP)/frame_raiz.bin
	./tests/test_frame_cache
	SDL_VIDEODRIVER=dummy ./tests/test_osd
	./tests/test_yuv_filters
	@rm -rf $(TEST_TMP)

clean:
	rm -f recovery player tests/gerar_arvore_teste tests/test_btree_frame tests/test_frame_cache tests/test_osd tests/test_yuv_filters
	rm -rf $(TEST_TMP)