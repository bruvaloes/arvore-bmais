#include "../src/player/yuv_filters.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    /* Frame sintetico 4x4 em yuv420p: Y = 16 bytes, U = 4 bytes, V = 4 bytes */
    unsigned char buf[24];
    for (int i = 0; i < 16; i++)
        buf[i] = (unsigned char)(10 + i);
    for (int i = 0; i < 4; i++) {
        buf[16 + i] = 40;
        buf[20 + i] = 200;
    }

    unsigned char esperado_inativo[24];
    memcpy(esperado_inativo, buf, sizeof buf);

    /* 1. Filtro inativo nao altera o frame */
    yuv_aplicar_filtro(buf, 4, 4, FILTRO_NENHUM);
    if (memcmp(buf, esperado_inativo, sizeof buf) != 0) {
        fprintf(stderr, "Erro: FILTRO_NENHUM modificou os bytes do frame.\n");
        return 1;
    }

    /* 2. Escala de cinza preserva Y e neutraliza U e V em 128 */
    yuv_aplicar_filtro(buf, 4, 4, FILTRO_ESCALA_CINZA);
    if (memcmp(buf, esperado_inativo, 16) != 0) {
        fprintf(stderr, "Erro: FILTRO_ESCALA_CINZA alterou o plano Y.\n");
        return 1;
    }
    for (int i = 16; i < 24; i++) {
        if (buf[i] != 128) {
            fprintf(stderr, "Erro: crominancia UV esperada 128, obtida %u.\n",
                    buf[i]);
            return 1;
        }
    }

    /* 3. Inversao de cores (255 - x) e reversivel ao aplicar duas vezes */
    memcpy(buf, esperado_inativo, sizeof buf);
    yuv_aplicar_filtro(buf, 4, 4, FILTRO_INVERTER_CORES);
    if (buf[0] != (unsigned char)(255 - 10) || buf[16] != (unsigned char)(255 - 40)) {
        fprintf(stderr, "Erro: FILTRO_INVERTER_CORES nao inverteu os canais.\n");
        return 1;
    }
    yuv_aplicar_filtro(buf, 4, 4, FILTRO_INVERTER_CORES);
    if (memcmp(buf, esperado_inativo, sizeof buf) != 0) {
        fprintf(stderr, "Erro: dupla inversao nao restaurou o frame original.\n");
        return 1;
    }

    /* 4. Transicao com t=0 equivale a aplicar so o filtro "de" */
    unsigned char saida[24];
    unsigned char referencia[24];
    memcpy(referencia, esperado_inativo, sizeof referencia);
    yuv_aplicar_filtro(referencia, 4, 4, FILTRO_ESCALA_CINZA);
    yuv_aplicar_filtro_transicao(saida, esperado_inativo, 4, 4,
                                 FILTRO_ESCALA_CINZA, FILTRO_INVERTER_CORES, 0.0);
    if (memcmp(saida, referencia, sizeof saida) != 0) {
        fprintf(stderr, "Erro: transicao com t=0 nao equivale ao filtro 'de'.\n");
        return 1;
    }

    /* 5. Transicao com t=1 equivale a aplicar so o filtro "para" */
    memcpy(referencia, esperado_inativo, sizeof referencia);
    yuv_aplicar_filtro(referencia, 4, 4, FILTRO_INVERTER_CORES);
    yuv_aplicar_filtro_transicao(saida, esperado_inativo, 4, 4,
                                 FILTRO_ESCALA_CINZA, FILTRO_INVERTER_CORES, 1.0);
    if (memcmp(saida, referencia, sizeof saida) != 0) {
        fprintf(stderr, "Erro: transicao com t=1 nao equivale ao filtro 'para'.\n");
        return 1;
    }

    /* 6. Transicao no meio do caminho (t=0.5) interpola linearmente entre
     * os dois filtros, byte a byte, sem alterar o frame de origem. */
    yuv_aplicar_filtro_transicao(saida, esperado_inativo, 4, 4,
                                 FILTRO_NENHUM, FILTRO_INVERTER_CORES, 0.5);
    unsigned char esperado_meio_y = (unsigned char)(10.0 + (245.0 - 10.0) * 0.5 + 0.5);
    if (saida[0] != esperado_meio_y) {
        fprintf(stderr,
                "Erro: transicao em t=0.5 esperava %u no plano Y, obteve %u.\n",
                esperado_meio_y, saida[0]);
        return 1;
    }
    if (memcmp(esperado_inativo, (unsigned char[24]){
                   10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
                   40, 40, 40, 40, 200, 200, 200, 200
               }, sizeof esperado_inativo) != 0) {
        fprintf(stderr, "Erro: frame de origem foi alterado pela transicao.\n");
        return 1;
    }

    printf("OK: Filtros YUV (inativo, escala de cinza, inversao e transicao) validados.\n");
    return 0;
}