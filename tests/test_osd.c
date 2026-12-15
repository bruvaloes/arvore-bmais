#include "../src/player/osd.h"
#include "../src/player/sdl_video.h"

#include <stdio.h>
#include <stdlib.h>

#define VID_W 640
#define VID_H 360

static int falhas = 0;

#define VERIFICA(cond, msg)                                              \
    do {                                                                 \
        if (!(cond)) {                                                   \
            fprintf(stderr, "FALHA: %s (linha %d)\n", msg, __LINE__);   \
            falhas++;                                                    \
        }                                                                \
    } while (0)

int main(void)
{
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);

    SdlVideo video;
    if (!sdl_video_init(&video, "teste", VID_W, VID_H)) {
        fprintf(stderr, "Falha ao iniciar SDL (driver dummy).\n");
        return 1;
    }

    int win_w = 0;
    int win_h = 0;
    SDL_GetWindowSize(video.window, &win_w, &win_h);
    fprintf(stderr, "janela: %dx%d, logico: %dx%d\n", win_w, win_h,
            VID_W, VID_H);

    /* Repete desenho com estados variados, incluindo a exibicao de tempo
     * acima de uma hora e o estado de replay no fim do video. */
    for (int i = 0; i < 500; i++) {
        int frame = i % 300;
        int total = 300;
        if (i % 4 == 0) {
            frame = 120000;
            total = 180000;
        }
        VERIFICA(sdl_video_renderizar_frame(&video), "renderizar_frame falhou");
        osd_desenhar(&video, i % 2 == 0, i % 7 == 0,
                     frame, total, 30);
        VERIFICA(sdl_video_apresentar(&video), "apresentar falhou");
    }

    /* SDL_RenderSetLogicalSize faz os eventos de mouse chegarem em
     * coordenadas logicas. Os pontos abaixo ja estao nesse espaco. */
    double margem_externa = (int)(VID_H * 0.025);
    double padding = (int)(VID_H * 0.012);
    if (padding < 4.0)
        padding = 4.0;
    double tempo_altura = (int)(VID_H * 0.026);
    if (tempo_altura < 16.0)
        tempo_altura = 16.0;
    double espaco_tempo_barra = (int)(VID_H * 0.008);
    if (espaco_tempo_barra < 5.0)
        espaco_tempo_barra = 5.0;
    double barra_altura = (int)(VID_H * 0.009);
    if (barra_altura < 4.0)
        barra_altura = 4.0;
    double espaco = (int)(VID_H * 0.014);
    if (espaco < 6.0)
        espaco = 6.0;
    double botao_lado = (int)(VID_H * 0.060);
    if (botao_lado < 24.0)
        botao_lado = 24.0;

    double faixa_x = margem_externa;
    double faixa_w = VID_W - 2.0 * margem_externa;
    double altura_painel = padding + tempo_altura + espaco_tempo_barra
                         + barra_altura + espaco + botao_lado + padding;
    double faixa_y = VID_H - margem_externa - altura_painel;
    double barra_x = faixa_x + padding;
    double barra_w = faixa_w - 2.0 * padding;
    double barra_y = faixa_y + padding + tempo_altura + espaco_tempo_barra;
    double botao_x = faixa_x + (faixa_w - botao_lado) / 2.0;
    double botao_y = barra_y + barra_altura + espaco;

    int x_meio_barra_logico = (int)(barra_x + barra_w / 2.0);
    int y_barra_logico = (int)(barra_y + barra_altura / 2.0);
    int x_botao_logico = (int)(botao_x + botao_lado / 2.0);
    int y_botao_logico = (int)(botao_y + botao_lado / 2.0);
    int total_frames = 300;

    int frame_destino = -999;
    OsdAcao acao = osd_evento_mouse_down(&video, x_meio_barra_logico,
                                         y_barra_logico, total_frames, false,
                                         &frame_destino);
    VERIFICA(acao == OSD_ACAO_SEEK, "clique no meio da barra deveria ser SEEK");
    VERIFICA(frame_destino >= 140 && frame_destino <= 160,
             "clique no meio da barra deveria ir aproximadamente ao meio");

    int x_esq_logico = (int)(barra_x + barra_w * 0.05);
    int x_dir_logico = (int)(barra_x + barra_w * 0.95);
    frame_destino = -999;
    acao = osd_evento_mouse_down(&video, x_esq_logico, y_barra_logico,
                                 total_frames, false, &frame_destino);
    VERIFICA(acao == OSD_ACAO_SEEK, "clique perto da esquerda deveria ser SEEK");
    VERIFICA(frame_destino >= 0 && frame_destino < total_frames / 4,
             "clique perto da esquerda deveria resultar em frame baixo");

    frame_destino = -999;
    acao = osd_evento_mouse_down(&video, x_dir_logico, y_barra_logico,
                                 total_frames, false, &frame_destino);
    VERIFICA(acao == OSD_ACAO_SEEK, "clique perto da direita deveria ser SEEK");
    VERIFICA(frame_destino > total_frames * 3 / 4,
             "clique perto da direita deveria resultar em frame alto");

    /* O mapeamento durante o arraste deve aceitar coordenadas alem das pontas
     * e limitar o destino ao primeiro/ultimo frame. */
    frame_destino = -999;
    VERIFICA(osd_frame_para_mouse(&video, -100, total_frames, &frame_destino),
             "mapeamento de arraste deveria aceitar x fora da janela");
    VERIFICA(frame_destino == 0, "arraste antes da barra deveria ir ao frame 0");
    VERIFICA(osd_frame_para_mouse(&video, win_w + 100, total_frames,
                                  &frame_destino),
             "mapeamento de arraste deveria aceitar x apos a janela");
    VERIFICA(frame_destino == total_frames - 1,
             "arraste depois da barra deveria ir ao ultimo frame");

    frame_destino = -999;
    acao = osd_evento_mouse_down(&video, x_botao_logico, y_botao_logico,
                                 total_frames, false, &frame_destino);
    VERIFICA(acao == OSD_ACAO_PLAY_PAUSE,
             "clique no botao deveria ser PLAY_PAUSE");
    acao = osd_evento_mouse_down(&video, x_botao_logico, y_botao_logico,
                                 total_frames, true, &frame_destino);
    VERIFICA(acao == OSD_ACAO_REPLAY,
             "clique no botao no fim do video deveria ser REPLAY");

    acao = osd_evento_mouse_down(&video, win_w / 2, 10, total_frames,
                                 false, &frame_destino);
    VERIFICA(acao == OSD_ACAO_NENHUMA,
             "clique fora dos controles deveria ser NENHUMA");

    acao = osd_evento_mouse_down(&video, x_meio_barra_logico, y_barra_logico,
                                 1, false, &frame_destino);
    VERIFICA(acao == OSD_ACAO_NENHUMA,
             "com um frame, clicar na barra nao deveria gerar SEEK");
    VERIFICA(!osd_frame_para_mouse(&video, x_meio_barra_logico, 0,
                                   &frame_destino),
             "mapeamento com total_frames zero deveria falhar");

    sdl_video_destroy(&video);

    if (falhas == 0)
        printf("OK: OSD (desenho, tempo, clique, arraste e replay) validado.\n");
    else
        fprintf(stderr, "%d verificacao(oes) falharam.\n", falhas);

    return falhas == 0 ? 0 : 1;
}
