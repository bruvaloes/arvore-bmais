#include "../src/player/osd.h"
#include "../src/player/sdl_video.h"

#include <stdio.h>
#include <stdlib.h>

#define VID_W 3840
#define VID_H 2160

static int falhas = 0;

#define VERIFICA(cond, msg)                                       \
    do {                                                          \
        if (!(cond)) {                                            \
            fprintf(stderr, "FALHA: %s (linha %d)\n", msg, __LINE__); \
            falhas++;                                              \
        }                                                          \
    } while (0)

int main(void)
{
    setenv("SDL_VIDEODRIVER", "dummy", 1);

    SdlVideo video;
    if (!sdl_video_init(&video, "teste", VID_W, VID_H)) {
        fprintf(stderr, "Falha ao iniciar SDL (driver dummy).\n");
        return 1;
    }

    int win_w, win_h;
    SDL_GetWindowSize(video.window, &win_w, &win_h);
    fprintf(stderr, "janela: %dx%d, logico: %dx%d\n", win_w, win_h, VID_W, VID_H);

    OsdEstado osd;
    osd_init(&osd);

    /* Repete o ciclo de desenho (como o loop principal faz a cada tick)
     * bastante vezes, pausado e nao pausado, pra pegar qualquer
     * out-of-bounds na rasterizacao do triangulo/retangulos. */
    for (int i = 0; i < 500; i++) {
        VERIFICA(sdl_video_renderizar_frame(&video), "renderizar_frame falhou");
        osd_desenhar(&video, i % 2 == 0, i % 300, 300);
        VERIFICA(sdl_video_apresentar(&video), "apresentar falhou");
    }

    /* Simula: pausar, clicar na barra de progresso (deve iniciar o
     * arraste), e arrastar por varias posicoes x, incluindo fora dos
     * limites da janela (arraste exagerado) e em cima do botao de
     * play/pause. */
    int total_frames = 300;
    int x_meio_janela = win_w / 2;
    int y_barra_aprox = win_h - 10; /* perto do rodape, dentro da faixa do overlay */

    int frame_destino = -999;
    OsdAcao acao = osd_evento_mouse_down(&osd, &video, x_meio_janela, y_barra_aprox,
                                         total_frames, &frame_destino);
    VERIFICA(acao == OSD_ACAO_SEEK, "clique no meio da barra deveria ser SEEK");
    VERIFICA(osd.arrastando_barra, "arrastando_barra deveria ficar true apos SEEK");
    VERIFICA(frame_destino >= 0 && frame_destino < total_frames,
             "frame_destino do clique inicial fora do intervalo");

    int xs[] = {0, -500, win_w / 4, win_w, win_w * 2, win_w - 1, -1, x_meio_janela};
    for (size_t i = 0; i < sizeof(xs) / sizeof(xs[0]); i++) {
        int fd = -999;
        bool houve = osd_evento_mouse_move(&osd, &video, xs[i], y_barra_aprox,
                                           total_frames, &fd);
        VERIFICA(houve, "mouse_move durante arraste deveria retornar true");
        VERIFICA(fd >= 0 && fd < total_frames,
                 "frame_destino do arraste fora do intervalo");

        /* Redesenha a cada "movimento", como o loop principal faria. */
        VERIFICA(sdl_video_renderizar_frame(&video), "renderizar_frame falhou no arraste");
        osd_desenhar(&video, true, fd, total_frames);
        VERIFICA(sdl_video_apresentar(&video), "apresentar falhou no arraste");
    }

    osd_evento_mouse_up(&osd);
    VERIFICA(!osd.arrastando_barra, "arrastando_barra deveria ficar false apos mouse_up");

    /* Depois do mouse up, mover o mouse nao deve mais mudar nada. */
    int fd_pos_up = -999;
    bool houve_pos_up = osd_evento_mouse_move(&osd, &video, 0, y_barra_aprox,
                                              total_frames, &fd_pos_up);
    VERIFICA(!houve_pos_up, "mouse_move apos mouse_up nao deveria ter efeito");

    /* Clique no botao de play/pause (canto esquerdo da faixa). Calcula
     * o centro do botao nas mesmas fracoes usadas por osd.c e converte
     * para coordenadas de janela pela escala real janela/logico. */
    double escala_x = (double)win_w / (double)VID_W;
    double escala_y = (double)win_h / (double)VID_H;
    double margem = VID_H * 0.02;
    double altura_faixa = VID_H * 0.07;
    double botao_lado = altura_faixa * 0.85;
    double botao_x_centro = margem + botao_lado / 2.0;
    double botao_y_centro = (VID_H - altura_faixa)
                            + (altura_faixa - botao_lado) / 2.0
                            + botao_lado / 2.0;
    int x_botao = (int)(botao_x_centro * escala_x);
    int y_botao = (int)(botao_y_centro * escala_y);
    frame_destino = -999;
    acao = osd_evento_mouse_down(&osd, &video, x_botao, y_botao, total_frames,
                                 &frame_destino);
    VERIFICA(acao == OSD_ACAO_PLAY_PAUSE, "clique no botao deveria ser PLAY_PAUSE");

    /* Clique fora de qualquer widget (topo da tela). */
    acao = osd_evento_mouse_down(&osd, &video, win_w / 2, 10, total_frames,
                                 &frame_destino);
    VERIFICA(acao == OSD_ACAO_NENHUMA, "clique fora dos widgets deveria ser NENHUMA");

    /* total_frames == 1 (video de um frame so): clicar na barra nao deve
     * iniciar arraste (nao ha o que buscar). */
    OsdEstado osd2;
    osd_init(&osd2);
    acao = osd_evento_mouse_down(&osd2, &video, x_meio_janela, y_barra_aprox, 1,
                                 &frame_destino);
    VERIFICA(acao == OSD_ACAO_NENHUMA, "com total_frames=1 clique na barra deveria ser NENHUMA");

    sdl_video_destroy(&video);

    if (falhas == 0)
        printf("OK: osd (overlay/mouse) validado com sucesso.\n");
    else
        fprintf(stderr, "%d verificacao(oes) falharam.\n", falhas);

    return falhas == 0 ? 0 : 1;
}
