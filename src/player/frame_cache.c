#include "frame_cache.h"

#include <stdlib.h>
#include <string.h>

static size_t hash_frame(int frame_idx)
{
    uint32_t x = (uint32_t)frame_idx;
    x = ((x >> 16) ^ x) * 0x45d9f3bu;
    x = ((x >> 16) ^ x) * 0x45d9f3bu;
    x = (x >> 16) ^ x;
    return (size_t)(x % CACHE_NUM_BUCKETS);
}

static void lru_remover(FrameCache *cache, CacheNode *node)
{
    if (node->lru_prev)
        node->lru_prev->lru_next = node->lru_next;
    else
        cache->lru_head = node->lru_next;

    if (node->lru_next)
        node->lru_next->lru_prev = node->lru_prev;
    else
        cache->lru_tail = node->lru_prev;

    node->lru_prev = NULL;
    node->lru_next = NULL;
}

static void lru_inserir_frente(FrameCache *cache, CacheNode *node)
{
    node->lru_prev = NULL;
    node->lru_next = cache->lru_head;

    if (cache->lru_head)
        cache->lru_head->lru_prev = node;
    else
        cache->lru_tail = node;

    cache->lru_head = node;
}

static void lru_mover_para_frente(FrameCache *cache, CacheNode *node)
{
    if (cache->lru_head == node)
        return;
    lru_remover(cache, node);
    lru_inserir_frente(cache, node);
}

static CacheNode *hash_buscar(FrameCache *cache, int frame_idx)
{
    size_t idx = hash_frame(frame_idx);
    CacheNode *atual = cache->buckets[idx];
    while (atual) {
        if (atual->frame_idx == frame_idx)
            return atual;
        atual = atual->hash_next;
    }
    return NULL;
}

static void hash_remover(FrameCache *cache, CacheNode *alvo)
{
    size_t idx = hash_frame(alvo->frame_idx);
    CacheNode *atual = cache->buckets[idx];
    CacheNode *anterior = NULL;

    while (atual) {
        if (atual == alvo) {
            if (anterior)
                anterior->hash_next = atual->hash_next;
            else
                cache->buckets[idx] = atual->hash_next;
            atual->hash_next = NULL;
            return;
        }
        anterior = atual;
        atual = atual->hash_next;
    }
}

static void evict_lru(FrameCache *cache)
{
    CacheNode *vitima = cache->lru_tail;
    if (!vitima)
        return;

    lru_remover(cache, vitima);
    hash_remover(cache, vitima);

    free(vitima->data);
    free(vitima);
    cache->tamanho_atual--;
}

bool frame_cache_init(FrameCache *cache, size_t capacidade, size_t frame_bytes)
{
    if (!cache || capacidade == 0 || frame_bytes == 0)
        return false;

    memset(cache, 0, sizeof *cache);
    cache->capacidade = capacidade;
    cache->frame_bytes = frame_bytes;
    return true;
}

void frame_cache_destroy(FrameCache *cache)
{
    if (!cache)
        return;

    CacheNode *atual = cache->lru_head;
    while (atual) {
        CacheNode *proximo = atual->lru_next;
        free(atual->data);
        free(atual);
        atual = proximo;
    }

    memset(cache, 0, sizeof *cache);
}

const unsigned char *frame_cache_get(FrameCache *cache, int frame_idx)
{
    if (!cache || frame_idx < 0)
        return NULL;

    CacheNode *node = hash_buscar(cache, frame_idx);
    if (!node) {
        cache->misses++;
        return NULL;
    }

    cache->hits++;
    lru_mover_para_frente(cache, node);
    return node->data;
}

const unsigned char *frame_cache_put(FrameCache *cache, int frame_idx,
                                     const unsigned char *src_data)
{
    if (!cache || frame_idx < 0 || !src_data)
        return NULL;

    CacheNode *existente = hash_buscar(cache, frame_idx);
    if (existente) {
        memcpy(existente->data, src_data, cache->frame_bytes);
        lru_mover_para_frente(cache, existente);
        return existente->data;
    }

    if (cache->tamanho_atual >= cache->capacidade)
        evict_lru(cache);

    CacheNode *novo = malloc(sizeof *novo);
    if (!novo)
        return NULL;

    novo->data = malloc(cache->frame_bytes);
    if (!novo->data) {
        free(novo);
        return NULL;
    }

    novo->frame_idx = frame_idx;
    memcpy(novo->data, src_data, cache->frame_bytes);
    novo->lru_prev = NULL;
    novo->lru_next = NULL;

    size_t idx = hash_frame(frame_idx);
    novo->hash_next = cache->buckets[idx];
    cache->buckets[idx] = novo;

    lru_inserir_frente(cache, novo);
    cache->tamanho_atual++;

    return novo->data;
}

bool frame_cache_fetch_btree(FrameCache *cache, BMais *arvore, int frame_idx,
                             unsigned char *dest_buf, size_t dest_size,
                             bool *cache_hit_out)
{
    size_t tamanho_frame = cache ? cache->frame_bytes : VIDEO_FRAME_BYTES;

    if (!arvore || !dest_buf || frame_idx < 0 || dest_size < tamanho_frame)
        return false;

    if (cache) {
        const unsigned char *cached = frame_cache_get(cache, frame_idx);
        if (cached) {
            memcpy(dest_buf, cached, tamanho_frame);
            if (cache_hit_out)
                *cache_hit_out = true;
            return true;
        }
    }

    if (cache_hit_out)
        *cache_hit_out = false;

    if (!btree_get_frame(arvore, frame_idx, dest_buf, dest_size))
        return false;

    if (cache)
        frame_cache_put(cache, frame_idx, dest_buf);

    return true;
}