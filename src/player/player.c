#include "../btree/bmais.h"
#include "sdl_video.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(const char *programa)
{
    fprintf(stderr,
            "Uso: %s <arquivo_dados> [arquivo_raiz]\n"
            "Se omitido, arquivo_raiz = raizABM.dat na mesma pasta do "
            "arquivo_dados.\n",
            programa);
}

static char *raiz_padrao(const char *dados)
{
    const char *barra_unix = strrchr(dados, '/');
    const char *barra_win = strrchr(dados, '\\');
    const char *barra = barra_unix;
    if (barra_win && (!barra || barra_win > barra))
        barra = barra_win;

    size_t prefixo = barra ? (size_t)(barra - dados) + 1 : 0;
    const char *nome_raiz = "raizABM.dat";

    char *caminho = malloc(prefixo + strlen(nome_raiz) + 1);
    if (!caminho)
        return NULL;
    memcpy(caminho, dados, prefixo);
    strcpy(caminho + prefixo, nome_raiz);
    return caminho;
}

static double ticks_para_ms(uint64_t ticks, uint64_t freq)
{
    return (double)ticks * 1000.0 / (double)freq;
}

int main(int argc, char *argv[])
{
    if (argc != 2 && argc != 3) {
        usage(argv[0]);
        return 1;
    }

    const char *caminho_dados = argv[1];
    char *raiz_alocada = NULL;
    const char *caminho_raiz = argc == 3 ? argv[2]
                                         : (raiz_alocada = raiz_padrao(caminho_dados));

    if (!caminho_raiz) {
        fprintf(stderr, "Falha ao montar o caminho do arquivo de raiz.\n");
        return 1;
    }

    BMais arvore;
    if (!bmais_abrir_leitura(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao abrir a arvore B+ (%s / %s).\n",
                caminho_dados, caminho_raiz);
        free(raiz_alocada);
        return 1;
    }

    unsigned char *frame_buf = malloc(VIDEO_FRAME_BYTES);
    if (!frame_buf) {
        fprintf(stderr, "Falha ao alocar %zu bytes para o frame.\n",
                VIDEO_FRAME_BYTES);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    SdlVideo video;
    if (!sdl_video_init(&video, "Arvore B+ YUV420P Player (3840x2160 @ 30 fps)",
                        VIDEO_LARGURA, VIDEO_ALTURA)) {
        free(frame_buf);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    const uint64_t perf_freq = SDL_GetPerformanceFrequency();
    const double frame_period_ms = 1000.0 / (double)VIDEO_FPS_PADRAO;

    bool executando = true;
    int frame_atual = 0;
    int frames_exibidos = 0;
    double soma_leitura_ms = 0.0;
    double soma_render_ms = 0.0;

    uint64_t inicio_reproducao = SDL_GetPerformanceCounter();
    double proximo_deadline_ms = 0.0;

    while (executando) {
        SDL_Event evento;
        while (SDL_PollEvent(&evento)) {
            if (evento.type == SDL_QUIT) {
                executando = false;
            } else if (evento.type == SDL_KEYDOWN) {
                SDL_Keycode sym = evento.key.keysym.sym;
                if (sym == SDLK_ESCAPE || sym == SDLK_q)
                    executando = false;
            }
        }

        if (!executando)
            break;

        uint64_t t0 = SDL_GetPerformanceCounter();
        bool leu = btree_get_frame(&arvore, frame_atual, frame_buf,
                                   VIDEO_FRAME_BYTES);
        uint64_t t1 = SDL_GetPerformanceCounter();

        if (!leu) {
            if (frame_atual == 0) {
                fprintf(stderr, "Nenhum frame valido encontrado na arvore B+.\n");
                sdl_video_destroy(&video);
                free(frame_buf);
                bmais_fechar(&arvore);
                free(raiz_alocada);
                return 1;
            }
            break;
        }

        if (!sdl_video_update_yuv420p(&video, frame_buf)
            || !sdl_video_present(&video)) {
            sdl_video_destroy(&video);
            free(frame_buf);
            bmais_fechar(&arvore);
            free(raiz_alocada);
            return 1;
        }
        uint64_t t2 = SDL_GetPerformanceCounter();

        soma_leitura_ms += ticks_para_ms(t1 - t0, perf_freq);
        soma_render_ms += ticks_para_ms(t2 - t1, perf_freq);

        frames_exibidos++;
        frame_atual++;

        double decorrido_total_ms =
            ticks_para_ms(t2 - inicio_reproducao, perf_freq);

        if (frames_exibidos == 1 || (frames_exibidos % 5) == 0) {
            double fps_medio = decorrido_total_ms > 0.0
                                   ? (double)frames_exibidos * 1000.0
                                         / decorrido_total_ms
                                   : (double)VIDEO_FPS_PADRAO;
            char titulo[128];
            snprintf(titulo, sizeof titulo,
                     "Arvore B+ Player | Frame %d | %.1f fps",
                     frame_atual, fps_medio);
            sdl_video_set_title(&video, titulo);
        }

        proximo_deadline_ms += frame_period_ms;
        if (proximo_deadline_ms > decorrido_total_ms) {
            double espera_ms = proximo_deadline_ms - decorrido_total_ms;
            if (espera_ms >= 1.0)
                SDL_Delay((uint32_t)espera_ms);
        } else if (decorrido_total_ms - proximo_deadline_ms > 200.0) {
            /* Evita aceleracao brusca apos eventual pico de latencia de disco. */
            proximo_deadline_ms = decorrido_total_ms;
        }
    }

    uint64_t fim_reproducao = SDL_GetPerformanceCounter();
    double total_s = ticks_para_ms(fim_reproducao - inicio_reproducao, perf_freq)
                     / 1000.0;
    double fps_final = total_s > 0.0 ? (double)frames_exibidos / total_s : 0.0;
    double media_leitura = frames_exibidos > 0
                               ? soma_leitura_ms / (double)frames_exibidos
                               : 0.0;
    double media_render = frames_exibidos > 0
                              ? soma_render_ms / (double)frames_exibidos
                              : 0.0;

    printf("Reproducao finalizada: %d frames em %.2f s "
           "(%.2f fps medio | leitura B+: %.2f ms/frame | render SDL: %.2f ms/frame)\n",
           frames_exibidos, total_s, fps_final, media_leitura, media_render);

    sdl_video_destroy(&video);
    free(frame_buf);
    bmais_fechar(&arvore);
    free(raiz_alocada);
    return 0;
}
