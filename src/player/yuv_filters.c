#include "yuv_filters.h"

#include <string.h>

const char *yuv_filtro_nome(FiltroYuv filtro)
{
    switch (filtro) {
    case FILTRO_ESCALA_CINZA:
        return "Cinza";
    case FILTRO_INVERTER_CORES:
        return "Negativo";
    case FILTRO_NENHUM:
    default:
        return "Nenhum";
    }
}

FiltroYuv yuv_filtro_proximo(FiltroYuv atual)
{
    int prox = ((int)atual + 1) % (int)FILTRO_CONTAGEM;
    return (FiltroYuv)prox;
}

void yuv_aplicar_filtro(unsigned char *frame_data, int largura, int altura,
                        FiltroYuv filtro)
{
    if (!frame_data || largura <= 0 || altura <= 0
        || (largura % 2) != 0 || (altura % 2) != 0
        || filtro == FILTRO_NENHUM) {
        return;
    }

    size_t y_size = (size_t)largura * (size_t)altura;
    size_t uv_size = y_size / 4u;
    size_t total_bytes = y_size + 2u * uv_size;

    if (filtro == FILTRO_ESCALA_CINZA) {
        /* Em YUV420p, crominancia neutra (sem cor) equivale a U = 128 e V = 128. */
        memset(frame_data + y_size, 128, 2u * uv_size);
    } else if (filtro == FILTRO_INVERTER_CORES) {
        for (size_t i = 0; i < total_bytes; i++)
            frame_data[i] = (unsigned char)(255u - frame_data[i]);
    }
}