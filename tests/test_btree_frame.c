#include "../src/btree/bmais.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_FRAMES 5
#define TEST_BLOCOS_POR_FRAME 64
#define TEST_FRAME_BYTES ((size_t)TEST_BLOCOS_POR_FRAME * BMAIS_BLOCO_TAM)

static unsigned char byte_esperado(int frame, int bloco, int offset)
{
    return (unsigned char)(((frame + 1) * 53 + bloco * 17 + offset * 7) & 0xFF);
}

static int verificar_frame(BMais *arvore, int indice)
{
    unsigned char *buf = malloc(TEST_FRAME_BYTES);
    if (!buf) {
        fprintf(stderr, "Falha ao alocar buffer de teste.\n");
        return 0;
    }

    size_t lidos = 0;
    if (!btree_get_frame_custom(arvore, indice, TEST_BLOCOS_POR_FRAME,
                                buf, TEST_FRAME_BYTES, &lidos)) {
        fprintf(stderr, "btree_get_frame_custom falhou para o frame %d.\n", indice);
        free(buf);
        return 0;
    }

    if (lidos != TEST_FRAME_BYTES) {
        fprintf(stderr, "Frame %d: esperados %zu bytes, lidos %zu.\n",
                indice, TEST_FRAME_BYTES, lidos);
        free(buf);
        return 0;
    }

    for (int b = 0; b < TEST_BLOCOS_POR_FRAME; b++) {
        for (int j = 0; j < BMAIS_BLOCO_TAM; j++) {
            unsigned char esp = byte_esperado(indice, b, j);
            unsigned char obt = buf[(size_t)b * BMAIS_BLOCO_TAM + (size_t)j];
            if (obt != esp) {
                fprintf(stderr,
                        "Divergencia no frame %d bloco %d offset %d: esperado %u, obtido %u.\n",
                        indice, b, j, esp, obt);
                free(buf);
                return 0;
            }
        }
    }

    free(buf);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <arquivo_dados> <arquivo_raiz>\n", argv[0]);
        return 1;
    }

    const char *caminho_dados = argv[1];
    const char *caminho_raiz = argv[2];

    remove(caminho_dados);
    remove(caminho_raiz);

    BMais arvore;
    if (!bmais_abrir(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao criar arvore de teste.\n");
        return 1;
    }

    /* 5 frames x 64 blocos = 320 chaves (> BMAIS_MAX = 100), forcando splits
     * de folhas e nos internos, alem de travessia por multiplas folhas. */
    for (int f = 0; f < TEST_FRAMES; f++) {
        for (int b = 0; b < TEST_BLOCOS_POR_FRAME; b++) {
            tItem item;
            item.chave = f * TEST_BLOCOS_POR_FRAME + b;
            item.tamanhoDados = BMAIS_BLOCO_TAM;
            for (int j = 0; j < BMAIS_BLOCO_TAM; j++)
                item.dados[j] = byte_esperado(f, b, j);

            if (!bmais_inserir(&arvore, item)) {
                fprintf(stderr, "Falha ao inserir chave %d.\n", item.chave);
                bmais_fechar(&arvore);
                return 1;
            }
        }
    }
    bmais_fechar(&arvore);

    if (!bmais_abrir_leitura(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao reabrir arvore em modo leitura.\n");
        return 1;
    }

    /* Leitura sequencial (0..TEST_FRAMES-1) */
    for (int f = 0; f < TEST_FRAMES; f++) {
        if (!verificar_frame(&arvore, f)) {
            bmais_fechar(&arvore);
            return 1;
        }
    }

    /* Leitura fora de ordem (acesso aleatorio sob demanda) */
    const int ordem[] = {TEST_FRAMES - 1, 0, 2, 4, 1, 3};
    for (size_t i = 0; i < sizeof(ordem) / sizeof(ordem[0]); i++) {
        if (!verificar_frame(&arvore, ordem[i])) {
            bmais_fechar(&arvore);
            return 1;
        }
    }

    /* Limites invalidos: indice negativo e alem do ultimo frame */
    unsigned char buf[BMAIS_BLOCO_TAM];
    size_t lidos = 0;
    if (btree_get_frame_custom(&arvore, -1, TEST_BLOCOS_POR_FRAME,
                               buf, sizeof buf, &lidos)) {
        fprintf(stderr, "Erro: aceitou indice negativo.\n");
        bmais_fechar(&arvore);
        return 1;
    }
    if (btree_get_frame_custom(&arvore, TEST_FRAMES, TEST_BLOCOS_POR_FRAME,
                               buf, sizeof buf, &lidos)) {
        fprintf(stderr, "Erro: aceitou frame inexistente (%d).\n", TEST_FRAMES);
        bmais_fechar(&arvore);
        return 1;
    }

    /* Buffer menor que o necessario deve falhar */
    if (btree_get_frame_custom(&arvore, 0, TEST_BLOCOS_POR_FRAME,
                               buf, sizeof buf, &lidos)) {
        fprintf(stderr, "Erro: aceitou buffer menor que o tamanho do frame.\n");
        bmais_fechar(&arvore);
        return 1;
    }

    bmais_fechar(&arvore);
    printf("OK: btree_get_frame validado em leitura sequencial, aleatoria e limites.\n");
    return 0;
}
