#include "../btree/bmais.h"
#include "frame_cache.h"
#include "osd.h"
#include "sdl_video.h"
#include "yuv_filters.h"

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SALTO_FRAMES 15
#define FPS_MINIMO 5
#define FPS_MAXIMO 120
#define FPS_PASSO 5
#define OSD_TEMPO_OCIOSO_MS 3000.0
#define FILTRO_TRANSICAO_MS 200.0

/* Logs de diagnostico: desative com -DPLAYER_DEBUG=0. */
#ifndef PLAYER_DEBUG
#define PLAYER_DEBUG 1
#endif
#if PLAYER_DEBUG
#define DEBUG_LOG(...) do { \
    fprintf(stderr, "[PLAYER] "); \
    fprintf(stderr, __VA_ARGS__); \
    fputc('\n', stderr); \
    fflush(stderr); \
} while (0)
#else
#define DEBUG_LOG(...) ((void)0)
#endif

static void usage(const char *programa)
{
    fprintf(stderr,
            "Uso: %s <arquivo_dados> [arquivo_raiz]\n"
            "Se omitido, arquivo_raiz = raizABM.dat na mesma pasta do "
            "arquivo_dados.\n\n"
            "Controles:\n"
            "  Espaco       : Pausar / Retomar\n"
            "  Seta Esq/Dir : Retroceder / Avancar 1 frame\n"
            "  PageUp/Down  : Saltar %d frames para frente / tras\n"
            "  + / -        : Aumentar / Diminuir taxa de quadros (FPS)\n"
            "  I            : Alternar reproducao normal / inversa\n"
            "  Mouse        : Mover/tecla revela OSD; oculta apos 3 s sem atividade\n"
            "  Barra OSD    : Clicar/arrastar para buscar (pausa durante o scrub)\n"
            "  Botao OSD    : Play/Pause ou Replay no fim do video\n"
            "  F            : Alternar filtro YUV (Nenhum / Cinza / Negativo)\n"
            "  ESC / Q      : Sair\n",
            programa, SALTO_FRAMES);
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

/* Permite ajustar o cache sem recompilar. Cada frame 4K ocupa cerca de 11,9 MiB. */
static size_t capacidade_cache_configurada(void)
{
    const char *valor = getenv("PLAYER_CACHE_FRAMES");
    if (!valor || !*valor)
        return CACHE_CAPACIDADE_PADRAO;

    char *fim = NULL;
    unsigned long capacidade = strtoul(valor, &fim, 10);
    if (fim == valor || *fim != '\0' || capacidade < 1
        || capacidade > CACHE_CAPACIDADE_MAXIMA) {
        fprintf(stderr,
                "PLAYER_CACHE_FRAMES deve estar entre 1 e %d; usando %d.\n",
                CACHE_CAPACIDADE_MAXIMA, CACHE_CAPACIDADE_PADRAO);
        return CACHE_CAPACIDADE_PADRAO;
    }

    return (size_t)capacidade;
}

/* Aloca o buffer de filtro apenas quando um filtro for realmente utilizado. */
static bool garantir_buffer_filtro(unsigned char **frame_exibido)
{
    if (*frame_exibido)
        return true;

    *frame_exibido = malloc(VIDEO_FRAME_BYTES);
    if (!*frame_exibido)
        fprintf(stderr, "Falha ao alocar %zu bytes para o buffer de filtro.\n",
                VIDEO_FRAME_BYTES);
    return *frame_exibido != NULL;
}

/* Progresso (0..1) de uma transicao suave (crossfade) entre dois filtros.
 * Zera *em_transicao assim que o tempo configurado se esgota. */
static double progresso_transicao_filtro(bool *em_transicao, uint64_t inicio,
                                         uint64_t agora, uint64_t perf_freq)
{
    if (!*em_transicao)
        return 1.0;

    double decorrido_ms = ticks_para_ms(agora - inicio, perf_freq);
    double t = decorrido_ms / FILTRO_TRANSICAO_MS;
    if (t >= 1.0) {
        t = 1.0;
        *em_transicao = false;
    }
    return t;
}

/* A sondagem usa a leitura direta da B+, sem inserir todos os frames
 * intermediarios no cache de playback. A existencia e verificada pelas
 * chaves inicial e final, sem carregar o conteudo completo do frame. */
static bool frame_existe(BMais *arvore, int indice)
{
    if (!arvore || indice < 0)
        return false;

    int64_t primeira_chave = (int64_t)indice * VIDEO_BLOCOS_POR_FRAME;
    int64_t ultima_chave = primeira_chave + VIDEO_BLOCOS_POR_FRAME - 1;
    if (ultima_chave > INT_MAX)
        return false;

    /* A busca pontual evita carregar os 12,44 MB de cada frame sondado.
     * O video usa blocos sequenciais de tamanho fixo na arvore B+. */
    tItem primeiro;
    tItem ultimo;
    return bmais_buscar(arvore, (int)primeira_chave, &primeiro)
        && primeiro.tamanhoDados == BMAIS_BLOCO_TAM
        && bmais_buscar(arvore, (int)ultima_chave, &ultimo)
        && ultimo.tamanhoDados == BMAIS_BLOCO_TAM;
}

/* Descobre quantos frames existem na arvore B+ por busca exponencial
 * (dobra o indice sondado ate encontrar um invalido) seguida de busca
 * binaria no intervalo encontrado. O frame 0 nao e carregado nesta etapa;
 * as sondagens nao ocupam o cache nem alteram suas estatisticas. Cada uma
 * consulta as duas chaves limite, sem copiar o conteudo de video. Retorna 0
 * se nem o frame 0 existir. */
static int descobrir_total_frames(BMais *arvore)
{
    int total = 0;
    if (frame_existe(arvore, 0)) {

        int lo = 0;
        int hi = 1;
        while (hi <= INT_MAX / 2 && frame_existe(arvore, hi)) {
            lo = hi;
            hi *= 2;
        }

        while (lo + 1 < hi) {
            int mid = lo + (hi - lo) / 2;
            if (frame_existe(arvore, mid))
                lo = mid;
            else
                hi = mid;
        }

        total = lo + 1;
    }
    return total;
}

/* Encerra o player num caminho de erro (apos a janela SDL ja estar
 * aberta), liberando todos os recursos nessa ordem antes de retornar o
 * codigo de saida. Usado por todo ponto do loop principal que detecta
 * falha de SDL/renderizacao. */
static int finalizar_com_erro(SdlVideo *video, FrameCache *cache,
                              unsigned char *frame_buf,
                              unsigned char *frame_exibido, BMais *arvore,
                              char *raiz_alocada)
{
    sdl_video_destroy(video);
    frame_cache_destroy(cache);
    free(frame_buf);
    free(frame_exibido);
    bmais_fechar(arvore);
    free(raiz_alocada);
    return 1;
}

static void alternar_pausa(bool *pausado, bool *precisa_atualizar_frame,
                           bool *ignorar_proximo_fps)
{
    *pausado = !*pausado;
    if (!*pausado) {
        *precisa_atualizar_frame = true;
        *ignorar_proximo_fps = true;
    }
}

static void registrar_atividade_osd(bool *visivel, bool *sujo,
                                    uint64_t *ultimo_evento, uint64_t agora)
{
    if (!*visivel) {
        *visivel = true;
        *sujo = true;
    }
    *ultimo_evento = agora;
}

static void reiniciar_reproducao(bool *pausado, bool *precisa_atualizar_frame,
                                 bool *ignorar_proximo_fps, bool *fim_do_video,
                                 int *frame_atual, bool modo_inverso,
                                 int total_frames)
{
    /* Em modo inverso, o inicio da nova reproducao e o ultimo frame. */
    *frame_atual = modo_inverso ? total_frames - 1 : 0;
    *pausado = false;
    *precisa_atualizar_frame = true;
    *ignorar_proximo_fps = true;
    *fim_do_video = false;
}

static void atualizar_titulo_janela(SdlVideo *video, int frame_idx,
                                    int total_frames_conhecido, int fps_alvo,
                                    double fps_real, bool pausado,
                                    bool inverso, FiltroYuv filtro,
                                    const FrameCache *cache)
{
    char total_str[24];
    if (total_frames_conhecido > 0)
        snprintf(total_str, sizeof total_str, "%d", total_frames_conhecido - 1);
    else
        snprintf(total_str, sizeof total_str, "?");

    double taxa_hit = 0.0;
    uint64_t total_acessos = cache->hits + cache->misses;
    if (total_acessos > 0)
        taxa_hit = ((double)cache->hits * 100.0) / (double)total_acessos;

    char titulo[224];
    snprintf(titulo, sizeof titulo,
             "Arvore B+ Player | Frame %d/%s | %s | Dir: %s | Filtro: %s | Alvo: %d fps (Real: %.1f) | Cache: %zu/%zu (%.0f%% hit)",
             frame_idx,
             total_str,
             pausado ? "PAUSADO" : "TOCANDO",
             inverso ? "INVERSA" : "NORMAL",
             yuv_filtro_nome(filtro),
             fps_alvo,
             fps_real,
             cache->tamanho_atual,
             cache->capacidade,
             taxa_hit);
    sdl_video_set_title(video, titulo);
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

    DEBUG_LOG("Abrindo dados: %s | raiz: %s", caminho_dados, caminho_raiz);

    BMais arvore;
    if (!bmais_abrir_leitura(&arvore, caminho_dados, caminho_raiz)) {
        fprintf(stderr, "Falha ao abrir a arvore B+ (%s / %s).\n",
                caminho_dados, caminho_raiz);
        free(raiz_alocada);
        return 1;
    }

    unsigned char *frame_buf = malloc(VIDEO_FRAME_BYTES);
    unsigned char *frame_exibido = NULL;
    if (!frame_buf) {
        fprintf(stderr, "Falha ao alocar %zu bytes para o frame.\n",
                VIDEO_FRAME_BYTES);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    size_t capacidade_cache = capacidade_cache_configurada();
    double memoria_cache_mib = ((double)capacidade_cache * (double)VIDEO_FRAME_BYTES)
                               / (1024.0 * 1024.0);
    DEBUG_LOG("Cache LRU: %zu frames (aprox. %.1f MiB).", capacidade_cache,
              memoria_cache_mib);

    FrameCache cache;
    if (!frame_cache_init(&cache, capacidade_cache, VIDEO_FRAME_BYTES)) {
        fprintf(stderr, "Falha ao inicializar o cache LRU de frames.\n");
        free(frame_buf);
        free(frame_exibido);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    /* A barra de progresso precisa conhecer o limite antes do primeiro frame.
     * A busca exponencial + binaria evita percorrer todos os frames. */
    DEBUG_LOG("Descobrindo total de frames...");
    int total_frames_conhecido = descobrir_total_frames(&arvore);
    DEBUG_LOG("Total descoberto: %d frames (indices 0 a %d)",
              total_frames_conhecido, total_frames_conhecido - 1);
    if (total_frames_conhecido == 0) {
        fprintf(stderr, "Nenhum frame valido encontrado na arvore B+.\n");
        frame_cache_destroy(&cache);
        free(frame_buf);
        free(frame_exibido);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    SdlVideo video;
    if (!sdl_video_init(&video, "Arvore B+ YUV420P Player (3840x2160 @ 30 fps)",
                        VIDEO_LARGURA, VIDEO_ALTURA)) {
        frame_cache_destroy(&cache);
        free(frame_buf);
        free(frame_exibido);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    DEBUG_LOG("Janela SDL inicializada; iniciando reproducao.");
    const uint64_t perf_freq = SDL_GetPerformanceFrequency();

    bool executando = true;
    bool pausado = false;
    bool modo_inverso = false;
    bool precisa_atualizar_frame = true;
    bool titulo_sujo = true;
    bool osd_visivel = true;
    bool osd_sujo = true;
    bool mouse_arrastando = false;
    bool ignorar_proximo_fps = false;
    bool fim_do_video = false;

    FiltroYuv filtro_atual = FILTRO_NENHUM;
    FiltroYuv filtro_anterior = FILTRO_NENHUM;
    bool filtro_em_transicao = false;
    uint64_t filtro_transicao_inicio = 0;
    int fps_alvo = VIDEO_FPS_PADRAO;
    int frame_atual = 0;

    int frames_exibidos = 0;
    double soma_leitura_ms = 0.0;
    double soma_render_ms = 0.0;

    uint64_t inicio_reproducao = SDL_GetPerformanceCounter();
    uint64_t ultimo_evento_osd = inicio_reproducao;
    uint64_t ultimo_tick_frame = inicio_reproducao;
    double fps_real_instantaneo = (double)fps_alvo;

    while (executando) {
        SDL_Event evento;
        while (SDL_PollEvent(&evento)) {
            if (evento.type == SDL_QUIT) {
                DEBUG_LOG("Evento SDL_QUIT recebido.");
                executando = false;
            } else if (evento.type == SDL_KEYDOWN) {
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
                SDL_Keycode sym = evento.key.keysym.sym;
                switch (sym) {
                case SDLK_ESCAPE:
                case SDLK_q:
                    DEBUG_LOG("Tecla de saida pressionada.");
                    executando = false;
                    break;

                case SDLK_SPACE:
                    DEBUG_LOG("Espaco: alternando reproducao (pausado=%d, fim=%d, frame=%d).",
                              pausado, fim_do_video, frame_atual);
                    if (fim_do_video) {
                        reiniciar_reproducao(&pausado, &precisa_atualizar_frame,
                                             &ignorar_proximo_fps, &fim_do_video,
                                             &frame_atual, modo_inverso,
                                             total_frames_conhecido);
                    } else {
                        alternar_pausa(&pausado, &precisa_atualizar_frame,
                                      &ignorar_proximo_fps);
                    }
                    break;

                case SDLK_RIGHT:
                    pausado = true;
                    if (frame_atual + 1 < total_frames_conhecido) {
                        frame_atual++;
                        fim_do_video = false;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                    }
                    break;

                case SDLK_LEFT:
                    pausado = true;
                    if (frame_atual > 0) {
                        frame_atual--;
                        fim_do_video = false;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                    }
                    break;

                case SDLK_PAGEUP: {
                    int frame_anterior = frame_atual;
                    frame_atual += SALTO_FRAMES;
                    if (frame_atual >= total_frames_conhecido)
                        frame_atual = total_frames_conhecido - 1;
                    if (frame_atual != frame_anterior)
                        fim_do_video = false;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    break;
                }

                case SDLK_PAGEDOWN: {
                    int frame_anterior = frame_atual;
                    frame_atual -= SALTO_FRAMES;
                    if (frame_atual < 0)
                        frame_atual = 0;
                    if (frame_atual != frame_anterior)
                        fim_do_video = false;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    break;
                }

                case SDLK_PLUS:
                case SDLK_KP_PLUS:
                case SDLK_EQUALS:
                    if (fps_alvo < FPS_MAXIMO) {
                        fps_alvo += FPS_PASSO;
                        if (fps_alvo > FPS_MAXIMO)
                            fps_alvo = FPS_MAXIMO;
                    }
                    break;

                case SDLK_MINUS:
                case SDLK_KP_MINUS:
                    if (fps_alvo > FPS_MINIMO) {
                        fps_alvo -= FPS_PASSO;
                        if (fps_alvo < FPS_MINIMO)
                            fps_alvo = FPS_MINIMO;
                    }
                    break;

                case SDLK_i:
                    modo_inverso = !modo_inverso;
                    ignorar_proximo_fps = true;
                    fim_do_video = false;
                    if (pausado) {
                        pausado = false;
                        precisa_atualizar_frame = true;
                    }
                    break;

                case SDLK_f:
                    /* Ignora apertos repetidos durante uma transicao: trocar
                     * o alvo no meio do crossfade faria o filtro "saltar"
                     * do ponto ja misturado para o filtro anterior puro. */
                    if (!filtro_em_transicao) {
                        filtro_anterior = filtro_atual;
                        filtro_atual = yuv_filtro_proximo(filtro_atual);
                        filtro_em_transicao = true;
                        filtro_transicao_inicio = SDL_GetPerformanceCounter();
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                    }
                    break;

                default:
                    break;
                }
                titulo_sujo = true;
                osd_sujo = true;
            } else if (evento.type == SDL_MOUSEMOTION) {
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
                if (mouse_arrastando && !(evento.motion.state & SDL_BUTTON_LMASK)) {
                    /* O botao-solto nao chegou por algum motivo (apesar do
                     * SDL_CaptureMouse); o proprio estado do evento de
                     * movimento ja mostra que o botao nao esta mais
                     * pressionado, entao encerra o arraste aqui mesmo. */
                    mouse_arrastando = false;
                    SDL_CaptureMouse(SDL_FALSE);
                }
                if (mouse_arrastando) {
                    int frame_destino;
                    if (osd_frame_para_mouse(&video, evento.motion.x,
                                             total_frames_conhecido,
                                             &frame_destino)
                        && frame_destino != frame_atual) {
                        frame_atual = frame_destino;
                        pausado = true;
                        fim_do_video = false;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                        titulo_sujo = true;
                        osd_sujo = true;
                    }
                }
            } else if (evento.type == SDL_MOUSEBUTTONDOWN
                      && evento.button.button == SDL_BUTTON_LEFT) {
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
                int frame_destino;
                OsdAcao acao = osd_evento_mouse_down(&video, evento.button.x,
                                                     evento.button.y,
                                                     total_frames_conhecido,
                                                     fim_do_video, &frame_destino);
                if (acao == OSD_ACAO_PLAY_PAUSE) {
                    alternar_pausa(&pausado, &precisa_atualizar_frame,
                                  &ignorar_proximo_fps);
                    titulo_sujo = true;
                    osd_sujo = true;
                } else if (acao == OSD_ACAO_REPLAY) {
                    DEBUG_LOG("Clique em REPLAY: reiniciando a partir do frame inicial do modo atual.");
                    reiniciar_reproducao(&pausado, &precisa_atualizar_frame,
                                         &ignorar_proximo_fps, &fim_do_video,
                                         &frame_atual, modo_inverso,
                                         total_frames_conhecido);
                    titulo_sujo = true;
                    osd_sujo = true;
                } else if (acao == OSD_ACAO_SEEK) {
                    DEBUG_LOG("Seek iniciado: frame %d -> %d; pausando.",
                              frame_atual, frame_destino);
                    frame_atual = frame_destino;
                    pausado = true;
                    fim_do_video = false;
                    mouse_arrastando = true;
                    /* Garante que o botao-solto chegue mesmo se o cursor
                     * sair da janela durante o arraste (senao o player
                     * nunca saberia que o botao foi solto). */
                    SDL_CaptureMouse(SDL_TRUE);
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    titulo_sujo = true;
                    osd_sujo = true;
                }
            } else if (evento.type == SDL_MOUSEBUTTONUP
                       && evento.button.button == SDL_BUTTON_LEFT) {
                mouse_arrastando = false;
                SDL_CaptureMouse(SDL_FALSE);
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
            }
        }

        if (!executando)
            break;

        uint64_t agora_osd = SDL_GetPerformanceCounter();
        double ociosidade_osd_ms = ticks_para_ms(agora_osd - ultimo_evento_osd,
                                                 perf_freq);
        if (osd_visivel && !mouse_arrastando
            && ociosidade_osd_ms >= OSD_TEMPO_OCIOSO_MS) {
            osd_visivel = false;
            osd_sujo = true;
        }

        if (precisa_atualizar_frame) {
            uint64_t t0 = SDL_GetPerformanceCounter();
            bool leu = frame_cache_fetch_btree(&cache, &arvore, frame_atual,
                                               frame_buf, VIDEO_FRAME_BYTES,
                                               NULL);
            uint64_t t1 = SDL_GetPerformanceCounter();

            if (!leu) {
                DEBUG_LOG("Falha ao ler frame %d da arvore B+.", frame_atual);
                fprintf(stderr, "Falha ao ler frame %d da arvore B+.\n",
                        frame_atual);
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }

            const unsigned char *frame_para_textura = frame_buf;
            if (filtro_em_transicao || filtro_atual != FILTRO_NENHUM) {
                if (!garantir_buffer_filtro(&frame_exibido)) {
                    return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
                }

                double t_filtro = progresso_transicao_filtro(&filtro_em_transicao,
                                                             filtro_transicao_inicio,
                                                             t1, perf_freq);
                yuv_aplicar_filtro_transicao(frame_exibido, frame_buf,
                                             VIDEO_LARGURA, VIDEO_ALTURA,
                                             filtro_anterior, filtro_atual, t_filtro);
                frame_para_textura = frame_exibido;
            }

            if (!sdl_video_update_yuv420p(&video, frame_para_textura)) {
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }
            uint64_t t2 = SDL_GetPerformanceCounter();

            if (ignorar_proximo_fps) {
                ignorar_proximo_fps = false;
            } else {
                double dt_frame_ms = ticks_para_ms(t2 - ultimo_tick_frame, perf_freq);
                if (dt_frame_ms > 0.0)
                    fps_real_instantaneo = 1000.0 / dt_frame_ms;
            }
            ultimo_tick_frame = t2;

            soma_leitura_ms += ticks_para_ms(t1 - t0, perf_freq);
            soma_render_ms += ticks_para_ms(t2 - t1, perf_freq);

            frames_exibidos++;
            if (frames_exibidos == 1 || frames_exibidos % 30 == 0
                || frame_atual == total_frames_conhecido - 1) {
                DEBUG_LOG("Frame exibido: %d/%d (exibidos=%d, estado=%s)",
                          frame_atual, total_frames_conhecido - 1, frames_exibidos,
                          pausado ? "PAUSADO" : "TOCANDO");
            }
            precisa_atualizar_frame = false;

            if (titulo_sujo || frames_exibidos % 5 == 0) {
                atualizar_titulo_janela(&video, frame_atual, total_frames_conhecido,
                                        fps_alvo, pausado ? 0.0 : fps_real_instantaneo,
                                        pausado, modo_inverso, filtro_atual, &cache);
                titulo_sujo = false;
            }

            if (!sdl_video_renderizar_frame(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }
            if (osd_visivel)
                osd_desenhar(&video, pausado, fim_do_video, frame_atual,
                             total_frames_conhecido, VIDEO_FPS_PADRAO);
            osd_sujo = false;
            if (!sdl_video_apresentar(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }
        } else if (titulo_sujo || osd_sujo || filtro_em_transicao) {
            if (titulo_sujo) {
                atualizar_titulo_janela(&video, frame_atual, total_frames_conhecido,
                                        fps_alvo, pausado ? 0.0 : fps_real_instantaneo,
                                        pausado, modo_inverso, filtro_atual, &cache);
                titulo_sujo = false;
            }

            if (filtro_em_transicao) {
                /* Nenhum frame novo foi lido da arvore; recalcula a mistura
                 * dos filtros a partir do frame original (frame_buf nunca e
                 * alterado) e reenvia a textura, pra animar mesmo pausado. */
                if (!garantir_buffer_filtro(&frame_exibido)) {
                    return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
                }

                double t_filtro = progresso_transicao_filtro(&filtro_em_transicao,
                                                             filtro_transicao_inicio,
                                                             SDL_GetPerformanceCounter(),
                                                             perf_freq);
                yuv_aplicar_filtro_transicao(frame_exibido, frame_buf,
                                             VIDEO_LARGURA, VIDEO_ALTURA,
                                             filtro_anterior, filtro_atual, t_filtro);
                if (!sdl_video_update_yuv420p(&video, frame_exibido)) {
                    return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
                }
            }

            /* Reapresenta a textura atual quando apenas o estado do OSD/filtro muda. */
            if (!sdl_video_renderizar_frame(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }
            if (osd_visivel)
                osd_desenhar(&video, pausado, fim_do_video, frame_atual,
                             total_frames_conhecido, VIDEO_FPS_PADRAO);
            osd_sujo = false;
            if (!sdl_video_apresentar(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, frame_exibido, &arvore, raiz_alocada);
            }
        }

        if (pausado) {
            SDL_Delay(15);
            continue;
        }

        const double frame_period_ms = 1000.0 / (double)fps_alvo;
        uint64_t agora = SDL_GetPerformanceCounter();
        double decorrido_desde_ultimo_ms = ticks_para_ms(agora - ultimo_tick_frame, perf_freq);

        if (decorrido_desde_ultimo_ms < frame_period_ms) {
            double restante_ms = frame_period_ms - decorrido_desde_ultimo_ms;
            if (restante_ms >= 2.0)
                SDL_Delay((uint32_t)(restante_ms - 1.0));
            continue;
        }

        if (!modo_inverso) {
            if (frame_atual + 1 >= total_frames_conhecido) {
                pausado = true;
                fim_do_video = true;
                DEBUG_LOG("Fim do video alcancado no sentido normal: frame atual=%d; pausando sem fechar a janela.",
                          frame_atual);
                titulo_sujo = true;
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
            } else {
                frame_atual++;
                precisa_atualizar_frame = true;
            }
        } else {
            if (frame_atual > 0) {
                frame_atual--;
                precisa_atualizar_frame = true;
            } else {
                pausado = true;
                fim_do_video = true;
                DEBUG_LOG("Inicio do video alcancado no modo inverso: frame atual=0; pausando sem fechar a janela.");
                titulo_sujo = true;
                registrar_atividade_osd(&osd_visivel, &osd_sujo,
                                        &ultimo_evento_osd,
                                        SDL_GetPerformanceCounter());
            }
        }
    }

    DEBUG_LOG("Encerrando loop principal; frames exibidos=%d, frame atual=%d, pausado=%d, fim=%d.",
              frames_exibidos, frame_atual, pausado, fim_do_video);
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
           "(%.2f fps medio | leitura/cache: %.2f ms/frame | render SDL: %.2f ms/frame | "
           "cache: %zu/%zu frames (~%.1f MiB | hits: %llu, misses: %llu))\n",
           frames_exibidos, total_s, fps_final, media_leitura, media_render,
           cache.tamanho_atual, cache.capacidade,
           ((double)cache.capacidade * (double)VIDEO_FRAME_BYTES) / (1024.0 * 1024.0),
           (unsigned long long)cache.hits, (unsigned long long)cache.misses);

    sdl_video_destroy(&video);
    frame_cache_destroy(&cache);
    free(frame_buf);
    free(frame_exibido);
    bmais_fechar(&arvore);
    free(raiz_alocada);
    return 0;
}