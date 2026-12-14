#include "../btree/bmais.h"
#include "frame_cache.h"
#include "osd.h"
#include "sdl_video.h"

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

static bool frame_existe(FrameCache *cache, BMais *arvore,
                         unsigned char *frame_buf, int indice)
{
    return frame_cache_fetch_btree(cache, arvore, indice, frame_buf,
                                   VIDEO_FRAME_BYTES, NULL);
}

/* Descobre quantos frames existem na arvore B+ por busca exponencial
 * (dobra o indice sondado ate encontrar um invalido) seguida de busca
 * binaria no intervalo encontrado. Usa o cache de frames para sondar,
 * mas desfaz o efeito dessas sondagens nas estatisticas de hit/miss
 * exibidas ao usuario, ja que nao correspondem a frames exibidos.
 * Retorna 0 se nem o frame 0 existir. */
static int descobrir_total_frames(FrameCache *cache, BMais *arvore,
                                  unsigned char *frame_buf)
{
    uint64_t hits_antes = cache->hits;
    uint64_t misses_antes = cache->misses;

    int total = 0;
    if (frame_existe(cache, arvore, frame_buf, 0)) {
        int lo = 0;
        int hi = 1;
        while (hi <= INT_MAX / 2 && frame_existe(cache, arvore, frame_buf, hi)) {
            lo = hi;
            hi *= 2;
        }

        while (lo + 1 < hi) {
            int mid = lo + (hi - lo) / 2;
            if (frame_existe(cache, arvore, frame_buf, mid))
                lo = mid;
            else
                hi = mid;
        }

        total = lo + 1;
    }

    cache->hits = hits_antes;
    cache->misses = misses_antes;
    return total;
}

/* Encerra o player num caminho de erro (apos a janela SDL ja estar
 * aberta), liberando todos os recursos nessa ordem antes de retornar o
 * codigo de saida. Usado por todo ponto do loop principal que detecta
 * falha de SDL/renderizacao. */
static int finalizar_com_erro(SdlVideo *video, FrameCache *cache,
                              unsigned char *frame_buf, BMais *arvore,
                              char *raiz_alocada)
{
    sdl_video_destroy(video);
    frame_cache_destroy(cache);
    free(frame_buf);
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

static void atualizar_titulo_janela(SdlVideo *video, int frame_idx,
                                    int total_frames_conhecido, int fps_alvo,
                                    double fps_real, bool pausado,
                                    bool inverso, const FrameCache *cache)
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

    char titulo[192];
    snprintf(titulo, sizeof titulo,
             "Arvore B+ Player | Frame %d/%s | %s | Dir: %s | Alvo: %d fps (Real: %.1f) | Cache: %zu/%zu (%.0f%% hit)",
             frame_idx,
             total_str,
             pausado ? "PAUSADO" : "TOCANDO",
             inverso ? "INVERSA" : "NORMAL",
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

    FrameCache cache;
    if (!frame_cache_init(&cache, CACHE_CAPACIDADE_PADRAO, VIDEO_FRAME_BYTES)) {
        fprintf(stderr, "Falha ao inicializar o cache LRU de frames.\n");
        free(frame_buf);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    int total_frames_conhecido = descobrir_total_frames(&cache, &arvore, frame_buf);
    if (total_frames_conhecido == 0) {
        fprintf(stderr, "Nenhum frame valido encontrado na arvore B+.\n");
        frame_cache_destroy(&cache);
        free(frame_buf);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    SdlVideo video;
    if (!sdl_video_init(&video, "Arvore B+ YUV420P Player (3840x2160 @ 30 fps)",
                        VIDEO_LARGURA, VIDEO_ALTURA)) {
        frame_cache_destroy(&cache);
        free(frame_buf);
        bmais_fechar(&arvore);
        free(raiz_alocada);
        return 1;
    }

    const uint64_t perf_freq = SDL_GetPerformanceFrequency();

    OsdEstado osd;
    osd_init(&osd);

    bool executando = true;
    bool pausado = false;
    bool modo_inverso = false;
    bool precisa_atualizar_frame = true;
    bool titulo_sujo = true;
    bool ignorar_proximo_fps = false;
    bool fim_do_video = false;

    int fps_alvo = VIDEO_FPS_PADRAO;
    int frame_atual = 0;
    int ultimo_frame_exibido = -1;

    int frames_exibidos = 0;
    double soma_leitura_ms = 0.0;
    double soma_render_ms = 0.0;

    uint64_t inicio_reproducao = SDL_GetPerformanceCounter();
    uint64_t ultimo_tick_frame = inicio_reproducao;
    double fps_real_instantaneo = (double)fps_alvo;

    while (executando) {
        SDL_Event evento;
        while (SDL_PollEvent(&evento)) {
            if (evento.type == SDL_QUIT) {
                executando = false;
            } else if (evento.type == SDL_KEYDOWN) {
                SDL_Keycode sym = evento.key.keysym.sym;
                switch (sym) {
                case SDLK_ESCAPE:
                case SDLK_q:
                    executando = false;
                    break;

                case SDLK_SPACE:
                    if (fim_do_video) {
                        frame_atual = modo_inverso ? total_frames_conhecido - 1 : 0;
                        pausado = false;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                        fim_do_video = false;
                    } else {
                        alternar_pausa(&pausado, &precisa_atualizar_frame,
                                      &ignorar_proximo_fps);
                    }
                    break;

                case SDLK_RIGHT:
                    pausado = true;
                    fim_do_video = false;
                    if (total_frames_conhecido < 0 || frame_atual + 1 < total_frames_conhecido) {
                        frame_atual++;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                    }
                    break;

                case SDLK_LEFT:
                    pausado = true;
                    fim_do_video = false;
                    if (frame_atual > 0) {
                        frame_atual--;
                        precisa_atualizar_frame = true;
                        ignorar_proximo_fps = true;
                    }
                    break;

                case SDLK_PAGEUP:
                    fim_do_video = false;
                    frame_atual += SALTO_FRAMES;
                    if (total_frames_conhecido > 0 && frame_atual >= total_frames_conhecido)
                        frame_atual = total_frames_conhecido - 1;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    break;

                case SDLK_PAGEDOWN:
                    fim_do_video = false;
                    frame_atual -= SALTO_FRAMES;
                    if (frame_atual < 0)
                        frame_atual = 0;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    break;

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

                default:
                    break;
                }
                titulo_sujo = true;
            } else if (evento.type == SDL_MOUSEMOTION) {
                int frame_destino;
                if (osd_evento_mouse_move(&osd, &video, evento.motion.x,
                                          evento.motion.y, total_frames_conhecido,
                                          &frame_destino)
                    && frame_destino != frame_atual) {
                    frame_atual = frame_destino;
                    pausado = true;
                    fim_do_video = false;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    titulo_sujo = true;
                }
            } else if (evento.type == SDL_MOUSEBUTTONDOWN
                      && evento.button.button == SDL_BUTTON_LEFT) {
                int frame_destino;
                OsdAcao acao = osd_evento_mouse_down(&osd, &video,
                                                     evento.button.x, evento.button.y,
                                                     total_frames_conhecido,
                                                     fim_do_video, &frame_destino);
                if (acao == OSD_ACAO_PLAY_PAUSE) {
                    alternar_pausa(&pausado, &precisa_atualizar_frame,
                                  &ignorar_proximo_fps);
                    titulo_sujo = true;
                } else if (acao == OSD_ACAO_REPLAY) {
                    frame_atual = modo_inverso ? total_frames_conhecido - 1 : 0;
                    pausado = false;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    fim_do_video = false;
                    titulo_sujo = true;
                } else if (acao == OSD_ACAO_SEEK) {
                    frame_atual = frame_destino;
                    pausado = true;
                    fim_do_video = false;
                    precisa_atualizar_frame = true;
                    ignorar_proximo_fps = true;
                    titulo_sujo = true;
                }
            } else if (evento.type == SDL_MOUSEBUTTONUP
                      && evento.button.button == SDL_BUTTON_LEFT) {
                osd_evento_mouse_up(&osd);
            }
        }

        if (!executando)
            break;

        if (precisa_atualizar_frame) {
            uint64_t t0 = SDL_GetPerformanceCounter();
            uint64_t hits_antes_sondagem = cache.hits;
            uint64_t misses_antes_sondagem = cache.misses;
            bool leu = frame_cache_fetch_btree(&cache, &arvore, frame_atual,
                                               frame_buf, VIDEO_FRAME_BYTES,
                                               NULL);
            uint64_t t1 = SDL_GetPerformanceCounter();

            if (!leu) {
                if (frame_atual == 0) {
                    fprintf(stderr, "Nenhum frame valido encontrado na arvore B+.\n");
                    return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
                }

                /* Saltos (PageUp/Down) podem ultrapassar o fim real do video;
                 * busca binaria pelo ultimo indice valido entre o limite
                 * inferior conhecido e o frame que falhou. */
                int lo = ultimo_frame_exibido >= 0 ? ultimo_frame_exibido : 0;
                int hi = frame_atual;
                while (lo + 1 < hi) {
                    int mid = lo + (hi - lo) / 2;
                    if (frame_cache_fetch_btree(&cache, &arvore, mid, frame_buf,
                                                VIDEO_FRAME_BYTES, NULL))
                        lo = mid;
                    else
                        hi = mid;
                }
                /* Nem a tentativa inicial (acima) nem as sondagens da busca
                 * binaria sao buscas exibidas ao usuario, entao nao devem
                 * contaminar a taxa de acerto do cache mostrada no titulo. */
                cache.hits = hits_antes_sondagem;
                cache.misses = misses_antes_sondagem;

                if (total_frames_conhecido < 0)
                    total_frames_conhecido = lo + 1;

                /* Mantem precisa_atualizar_frame=true: a proxima volta do
                 * loop busca (cache hit garantido pela sondagem acima) e
                 * efetivamente apresenta o frame `lo` na tela, evitando que
                 * a imagem exibida fique dessincronizada do titulo. */
                frame_atual = lo;
                pausado = true;
                fim_do_video = true;
                ignorar_proximo_fps = true;
                titulo_sujo = true;
                continue;
            }

            if (!sdl_video_update_yuv420p(&video, frame_buf)) {
                return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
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

            ultimo_frame_exibido = frame_atual;
            frames_exibidos++;
            precisa_atualizar_frame = false;

            /* Em reproducao continua a taxa alvo pode chegar a 120 fps;
             * atualizar o titulo a cada frame gera chamadas desnecessarias
             * ao SO. So forca a atualizacao imediata quando algo relevante
             * mudou (titulo_sujo), senao usa a mesma cadencia do throttle
             * original (a cada 5 frames exibidos). */
            if (titulo_sujo || frames_exibidos % 5 == 0) {
                atualizar_titulo_janela(&video, frame_atual, total_frames_conhecido,
                                        fps_alvo, pausado ? 0.0 : fps_real_instantaneo,
                                        pausado, modo_inverso, &cache);
                titulo_sujo = false;
            }

            if (!sdl_video_renderizar_frame(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
            }
            osd_desenhar(&video, pausado, fim_do_video, frame_atual, total_frames_conhecido);
            if (!sdl_video_apresentar(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
            }
        } else if (titulo_sujo) {
            atualizar_titulo_janela(&video, frame_atual, total_frames_conhecido,
                                    fps_alvo, pausado ? 0.0 : fps_real_instantaneo,
                                    pausado, modo_inverso, &cache);
            titulo_sujo = false;

            /* Nada novo foi lido da arvore (so um estado mudou: pausa,
             * fps, clique no play/pause etc.), mas o overlay precisa
             * refletir isso mesmo sem frame novo. */
            if (!sdl_video_renderizar_frame(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
            }
            osd_desenhar(&video, pausado, fim_do_video, frame_atual, total_frames_conhecido);
            if (!sdl_video_apresentar(&video)) {
                return finalizar_com_erro(&video, &cache, frame_buf, &arvore, raiz_alocada);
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

        /* Hora de avancar ou retroceder para o proximo frame */
        if (!modo_inverso) {
            if (total_frames_conhecido > 0 && frame_atual + 1 >= total_frames_conhecido) {
                pausado = true;
                fim_do_video = true;
                titulo_sujo = true;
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
                titulo_sujo = true;
            }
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
           "(%.2f fps medio | leitura/cache: %.2f ms/frame | render SDL: %.2f ms/frame | "
           "cache hits: %llu, misses: %llu)\n",
           frames_exibidos, total_s, fps_final, media_leitura, media_render,
           (unsigned long long)cache.hits, (unsigned long long)cache.misses);

    sdl_video_destroy(&video);
    frame_cache_destroy(&cache);
    free(frame_buf);
    bmais_fechar(&arvore);
    free(raiz_alocada);
    return 0;
}