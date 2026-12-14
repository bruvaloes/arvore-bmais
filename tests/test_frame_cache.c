#include "../src/btree/bmais.h"
#include "../src/player/frame_cache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MINI_FRAME_BYTES 64

static void preencher_padrao(unsigned char *buf, size_t tam, unsigned char valor)
{
    memset(buf, valor, tam);
    buf[0] = valor;
    buf[tam - 1] = (unsigned char)(valor ^ 0xFFu);
}

int main(void)
{
    FrameCache cache;
    if (!frame_cache_init(&cache, 3, MINI_FRAME_BYTES)) {
        fprintf(stderr, "Falha ao iniciar FrameCache.\n");
        return 1;
    }

    unsigned char f0[MINI_FRAME_BYTES], f1[MINI_FRAME_BYTES];
    unsigned char f2[MINI_FRAME_BYTES], f3[MINI_FRAME_BYTES];
    preencher_padrao(f0, MINI_FRAME_BYTES, 10);
    preencher_padrao(f1, MINI_FRAME_BYTES, 20);
    preencher_padrao(f2, MINI_FRAME_BYTES, 30);
    preencher_padrao(f3, MINI_FRAME_BYTES, 40);

    /* Miss inicial */
    if (frame_cache_get(&cache, 0) != NULL || cache.misses != 1) {
        fprintf(stderr, "Erro: esperado miss no frame 0.\n");
        frame_cache_destroy(&cache);
        return 1;
    }

    /* Insere frames 0, 1, 2 (atinge capacidade maxima = 3) */
    frame_cache_put(&cache, 0, f0);
    frame_cache_put(&cache, 1, f1);
    frame_cache_put(&cache, 2, f2);

    /* Acessa frame 0 novamente -> hit e move frame 0 para MRU (frame 1 vira LRU) */
    const unsigned char *p0 = frame_cache_get(&cache, 0);
    if (!p0 || memcmp(p0, f0, MINI_FRAME_BYTES) != 0 || cache.hits != 1) {
        fprintf(stderr, "Erro: esperado hit valido no frame 0.\n");
        frame_cache_destroy(&cache);
        return 1;
    }

    /* Insere frame 3 -> deve remover o frame 1 (LRU) e manter 0, 2, 3 */
    frame_cache_put(&cache, 3, f3);

    if (cache.tamanho_atual != 3) {
        fprintf(stderr, "Erro: tamanho do cache deveria ser 3, mas e %zu.\n",
                cache.tamanho_atual);
        frame_cache_destroy(&cache);
        return 1;
    }

    if (frame_cache_get(&cache, 1) != NULL) {
        fprintf(stderr, "Erro: frame 1 deveria ter sofrido eviction LRU.\n");
        frame_cache_destroy(&cache);
        return 1;
    }

    if (!frame_cache_get(&cache, 0) || !frame_cache_get(&cache, 2)
        || !frame_cache_get(&cache, 3)) {
        fprintf(stderr, "Erro: frames 0, 2 e 3 deveriam permanecer no cache.\n");
        frame_cache_destroy(&cache);
        return 1;
    }

    frame_cache_destroy(&cache);
    printf("OK: FrameCache (Hash Table + LRU) validado com sucesso.\n");
    return 0;
}