#include "yuv_filters.h"

#include <stdbool.h>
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

/* Valor que o byte original teria apos o filtro indicado, sem gravar nada
 * de volta no buffer: usado para misturar dois filtros byte a byte. */
static unsigned char valor_filtrado(unsigned char original, bool crominancia,
                                    FiltroYuv filtro)
{
    switch (filtro) {
    case FILTRO_ESCALA_CINZA:
        return crominancia ? (unsigned char)128u : original;
    case FILTRO_INVERTER_CORES:
        return (unsigned char)(255u - original);
    case FILTRO_NENHUM:
    default:
        return original;
    }
}

void yuv_aplicar_filtro_transicao(unsigned char *frame_saida,
                                  const unsigned char *frame_origem,
                                  int largura, int altura,
                                  FiltroYuv de, FiltroYuv para, double t)
{
    if (!frame_saida || !frame_origem || largura <= 0 || altura <= 0
        || (largura % 2) != 0 || (altura % 2) != 0) {
        return;
    }

    if (t <= 0.0 || de == para) {
        memcpy(frame_saida, frame_origem, (size_t)largura * (size_t)altura
                                           + 2u * ((size_t)largura * (size_t)altura / 4u));
        yuv_aplicar_filtro(frame_saida, largura, altura, de);
        return;
    }
    if (t >= 1.0) {
        memcpy(frame_saida, frame_origem, (size_t)largura * (size_t)altura
                                           + 2u * ((size_t)largura * (size_t)altura / 4u));
        yuv_aplicar_filtro(frame_saida, largura, altura, para);
        return;
    }

    size_t y_size = (size_t)largura * (size_t)altura;
    size_t uv_size = y_size / 4u;
    size_t total_bytes = y_size + 2u * uv_size;

    for (size_t i = 0; i < total_bytes; i++) {
        bool crominancia = i >= y_size;
        double a = valor_filtrado(frame_origem[i], crominancia, de);
        double b = valor_filtrado(frame_origem[i], crominancia, para);
        double v = a + (b - a) * t;
        if (v < 0.0)
            v = 0.0;
        if (v > 255.0)
            v = 255.0;
        frame_saida[i] = (unsigned char)(v + 0.5);
    }
}