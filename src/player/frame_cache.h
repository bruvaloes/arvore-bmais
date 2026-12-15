#ifndef FRAME_CACHE_H
#define FRAME_CACHE_H

#include "../btree/bmais.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CACHE_CAPACIDADE_PADRAO 4
#define CACHE_CAPACIDADE_MAXIMA 32
#define CACHE_NUM_BUCKETS 67

typedef struct CacheNode {
    int frame_idx;
    unsigned char *data;
    struct CacheNode *hash_next;
    struct CacheNode *lru_prev;
    struct CacheNode *lru_next;
} CacheNode;

typedef struct {
    CacheNode *buckets[CACHE_NUM_BUCKETS];
    CacheNode *lru_head; /* Mais recentemente usado (MRU) */
    CacheNode *lru_tail; /* Menos recentemente usado (LRU - alvo de eviction) */
    size_t capacidade;
    size_t tamanho_atual;
    size_t frame_bytes;
    uint64_t hits;
    uint64_t misses;
} FrameCache;

bool frame_cache_init(FrameCache *cache, size_t capacidade, size_t frame_bytes);
void frame_cache_destroy(FrameCache *cache);

/* Busca o frame no cache (O(1) medio). */
const unsigned char *frame_cache_get(FrameCache *cache, int frame_idx);

/* Insere ou atualiza o frame no cache, aplicando eviction LRU se cheio. */
const unsigned char *frame_cache_put(FrameCache *cache, int frame_idx,
                                     const unsigned char *src_data);

/* Consulta o cache; em caso de miss, le da arvore B+ e armazena no cache. */
bool frame_cache_fetch_btree(FrameCache *cache, BMais *arvore, int frame_idx,
                             unsigned char *dest_buf, size_t dest_size,
                             bool *cache_hit_out);

#endif