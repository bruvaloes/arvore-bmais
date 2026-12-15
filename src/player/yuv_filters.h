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

/* Escreve em frame_saida uma mistura (crossfade) entre o filtro "de" e o
 * filtro "para" aplicados sobre frame_origem, com t em [0, 1] indicando o
 * progresso da transicao (0 = so "de", 1 = so "para"). frame_origem nunca
 * e alterado, entao pode ser recalculada a qualquer momento (inclusive
 * com o video pausado) sem perder os dados originais do frame. */
void yuv_aplicar_filtro_transicao(unsigned char *frame_saida,
                                  const unsigned char *frame_origem,
                                  int largura, int altura,
                                  FiltroYuv de, FiltroYuv para, double t);

#endif