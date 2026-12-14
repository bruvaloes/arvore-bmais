#ifndef OSD_H
#define OSD_H

#include "sdl_video.h"

#include <stdbool.h>

typedef enum {
    OSD_ACAO_NENHUMA = 0,
    OSD_ACAO_PLAY_PAUSE,
    OSD_ACAO_SEEK
} OsdAcao;

typedef struct {
    bool arrastando_barra;
} OsdEstado;

void osd_init(OsdEstado *osd);

/* Desenha o botao de play/pause e a barra de progresso sobre o frame ja
 * copiado para o back buffer. Chamar depois de sdl_video_renderizar_frame()
 * e antes de sdl_video_apresentar(). */
void osd_desenhar(SdlVideo *video, bool pausado, int frame_atual,
                  int total_frames);

/* Trata um clique do botao esquerdo do mouse (coordenadas de janela).
 * Retorna a acao correspondente; se for OSD_ACAO_SEEK, preenche
 * *frame_destino com o frame indicado pela posicao na barra. */
OsdAcao osd_evento_mouse_down(OsdEstado *osd, SdlVideo *video,
                              int x_janela, int y_janela,
                              int total_frames, int *frame_destino);

/* Chamar em todo SDL_MOUSEMOTION. So tem efeito se o arraste da barra
 * estiver em andamento (iniciado por um osd_evento_mouse_down que
 * retornou OSD_ACAO_SEEK). Retorna true e preenche *frame_destino
 * quando a posicao resulta em um novo frame de destino. */
bool osd_evento_mouse_move(const OsdEstado *osd, SdlVideo *video,
                           int x_janela, int y_janela,
                           int total_frames, int *frame_destino);

void osd_evento_mouse_up(OsdEstado *osd);

#endif
