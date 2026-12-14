#ifndef YUV_FILTERS_H
#define YUV_FILTERS_H

#include <stddef.h>

typedef enum {
    FILTRO_NENHUM = 0,
    FILTRO_ESCALA_CINZA,
    FILTRO_INVERTER_CORES,
    FILTRO_CONTAGEM
} FiltroYuv;

/* Retorna o nome curto do filtro para exibicao na barra de titulo. */
const char *yuv_filtro_nome(FiltroYuv filtro);

/* Avanca ciclicamente para o proximo filtro disponivel. */
FiltroYuv yuv_filtro_proximo(FiltroYuv atual);

/* Aplica o filtro selecionado in-place sobre um buffer yuv420p. */
void yuv_aplicar_filtro(unsigned char *frame_data, int largura, int altura,
                        FiltroYuv filtro);

#endif