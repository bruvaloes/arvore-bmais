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

    printf("OK: Filtros YUV (inativo, escala de cinza e inversao) validados.\n");
    return 0;
}