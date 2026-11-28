#include "../btree/bmais.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(const char *programa)
{
    fprintf(stderr,
            "Uso: %s <arquivo_dados> <arquivo_saida.yuv> [arquivo_raiz]\n"
            "Se omitido, arquivo_raiz = raizABM.dat na mesma pasta do "
            "arquivo_dados.\n",
            programa);
}

static char *raiz_padrao(const char *dados)
{
    const char *barra = strrchr(dados, '/');
    size_t prefixo = barra ? (size_t)(barra - dados) + 1 : 0;
    const char *nome_raiz = "raizABM.dat";

    char *caminho = malloc(prefixo + strlen(nome_raiz) + 1);
    if (!caminho)
        return NULL;
    memcpy(caminho, dados, prefixo);
    strcpy(caminho + prefixo, nome_raiz);
    return caminho;
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4) {
        usage(argv[0]);
        return 1;
    }

    const char *caminho_dados = argv[1];
    const char *caminho_saida = argv[2];
    char *raiz_alocada = NULL;
    const char *caminho_raiz = argc == 4 ? argv[3]
                                          : (raiz_alocada = raiz_padrao(caminho_dados));

    if (!caminho_raiz) {
        fprintf(stderr, "Falha ao montar o caminho do arquivo de raiz.\n");
        return 1;
    }

    BMais arvore;
    if (!bmais_abrir(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao abrir a arvore B+ (%s / %s).\n",
                caminho_dados, caminho_raiz);
        free(raiz_alocada);
        return 1;
    }

    FILE *saida = fopen(caminho_saida, "wb");
    if (!saida) {
        fprintf(stderr, "Falha ao criar o arquivo de saida: %s\n", caminho_saida);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    tItem item;
    int chave = 0;
    long blocos_escritos = 0;

    while (bmais_buscar(&arvore, chave, &item)) {
        if (item.tamanhoDados > 0 &&
            fwrite(item.dados, 1, (size_t)item.tamanhoDados, saida) !=
                (size_t)item.tamanhoDados) {
            fprintf(stderr, "Falha ao escrever o bloco da chave %d.\n", chave);
            fclose(saida);
            bmais_fechar(&arvore);
            free(raiz_alocada);
            return 1;
        }
        blocos_escritos++;
        chave++;
    }

    printf("Blocos recuperados: %ld (chaves 0..%d)\n", blocos_escritos, chave - 1);

    fclose(saida);
    bmais_fechar(&arvore);
    free(raiz_alocada);
    return 0;
}
