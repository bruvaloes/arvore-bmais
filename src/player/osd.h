#ifndef OSD_H
#define OSD_H

#include "sdl_video.h"

#include <stdbool.h>

typedef enum {
    OSD_ACAO_NENHUMA = 0,
    OSD_ACAO_PLAY_PAUSE,
    OSD_ACAO_SEEK,
    OSD_ACAO_REPLAY
} OsdAcao;

/* Desenha o OSD sobre o frame ja renderizado. O tempo do video e calculado
 * com fps_video (a taxa original do arquivo, nao a velocidade de playback). */
void osd_desenhar(SdlVideo *video, bool pausado, bool fim_do_video,
                  int frame_atual, int total_frames, int fps_video);

/* Trata clique esquerdo usando coordenadas logicas dos eventos SDL2. */
OsdAcao osd_evento_mouse_down(SdlVideo *video, int x_janela, int y_janela,
                              int total_frames, bool fim_do_video,
                              int *frame_destino);

/* Converte a coordenada horizontal logica atual do mouse em um frame. Durante o
 * arraste, os valores fora da barra sao limitados ao primeiro/ultimo frame. */
bool osd_frame_para_mouse(SdlVideo *video, int x_janela, int total_frames,
                          int *frame_destino);

#endif
