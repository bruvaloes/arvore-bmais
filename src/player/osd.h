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

/* Desenha a barra de progresso e, centralizado abaixo dela, o botao de
 * play/pause (ou de replay, quando fim_do_video). Chamar depois de
 * sdl_video_renderizar_frame() e antes de sdl_video_apresentar(). */
void osd_desenhar(SdlVideo *video, bool pausado, bool fim_do_video,
                  int frame_atual, int total_frames);

/* Trata um clique do botao esquerdo do mouse (coordenadas de janela).
 * Retorna a acao correspondente; se for OSD_ACAO_SEEK, preenche
 * *frame_destino com o frame indicado pela posicao clicada na barra.
 * Quando fim_do_video e o clique e no botao, retorna OSD_ACAO_REPLAY em
 * vez de OSD_ACAO_PLAY_PAUSE. */
OsdAcao osd_evento_mouse_down(SdlVideo *video, int x_janela, int y_janela,
                              int total_frames, bool fim_do_video,
                              int *frame_destino);

#endif
