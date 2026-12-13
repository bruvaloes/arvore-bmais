#include "../src/btree/bmais.h"

#include <stdio.h>
#include <stdlib.h>

#define NUM_ITENS 250

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr,
                "Uso: %s <arquivo_dados> <arquivo_raiz> <arquivo_esperado>\n",
                argv[0]);
        return 1;
    }

    const char *caminho_dados = argv[1];
    const char *caminho_raiz = argv[2];
    const char *caminho_esperado = argv[3];

    remove(caminho_dados);
    remove(caminho_raiz);

    BMais arvore;
    if (!bmais_abrir(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao criar a arvore de teste.\n");
        return 1;
    }

    FILE *esperado = fopen(caminho_esperado, "wb");
    if (!esperado) {
        fprintf(stderr, "Falha ao criar o arquivo esperado.\n");
        bmais_fechar(&arvore);
        return 1;
    }

    /* NUM_ITENS > BMAIS_MAX (100) força splits de folha e de nó interno,
     * então o teste cobre tanto o percurso sequencial de chaves quanto a
     * busca em uma árvore com mais de um nível. */
    for (int chave = 0; chave < NUM_ITENS; chave++) {
        tItem item = {.chave = chave, .tamanhoDados = 1 + (chave * 37) % 1024};
        for (int j = 0; j < item.tamanhoDados; j++)
            item.dados[j] = (unsigned char)((chave * 7 + j) & 0xFF);

        if (!bmais_inserir(&arvore, item)) {
            fprintf(stderr, "Falha ao inserir a chave %d.\n", chave);
            fclose(esperado);
            bmais_fechar(&arvore);
            return 1;
        }
        fwrite(item.dados, 1, (size_t)item.tamanhoDados, esperado);
    }

    fclose(esperado);
    bmais_fechar(&arvore);
    return 0;
}
