#ifndef BMAIS_SEM_CABECALHO_H
#define BMAIS_SEM_CABECALHO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define BMAIS_MAX 100
#define BMAIS_BLOCO_TAM 1024

#define VIDEO_LARGURA 3840
#define VIDEO_ALTURA 2160
#define VIDEO_FPS_PADRAO 30
#define VIDEO_FRAME_BYTES ((size_t)VIDEO_LARGURA * (size_t)VIDEO_ALTURA * 3u / 2u)
#define VIDEO_BLOCOS_POR_FRAME ((int)(VIDEO_FRAME_BYTES / BMAIS_BLOCO_TAM))

typedef struct {
    int chave;
    unsigned char dados[BMAIS_BLOCO_TAM];
    int tamanhoDados;
} tItem;

typedef struct {
    FILE *dados;
    FILE *arquivo_raiz;
    char nome_dados[260];
    int raiz;
} BMais;

bool bmais_abrir(BMais *arvore, const char *dados, const char *raiz);
bool bmais_abrir_leitura(BMais *arvore, const char *dados, const char *raiz);
void bmais_fechar(BMais *arvore);
bool bmais_limpar(BMais *arvore);

bool bmais_inserir(BMais *arvore, tItem item);
bool bmais_remover(BMais *arvore, int chave);
bool bmais_buscar(BMais *arvore, int chave, tItem *item);

int64_t bmais_ler_blocos(BMais *arvore, int chave_inicial, int qtd_blocos,
                         unsigned char *buffer, size_t tamanho_buffer);
bool btree_get_frame_custom(BMais *arvore, int indice_do_frame,
                            int blocos_por_frame, unsigned char *buffer,
                            size_t tamanho_buffer, size_t *bytes_lidos);
bool btree_get_frame(BMais *arvore, int indice_do_frame,
                     unsigned char *buffer, size_t tamanho_buffer);

#endif
