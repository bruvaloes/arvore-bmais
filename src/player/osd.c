#include "osd.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* O layout e proporcional a altura logica do video, portanto acompanha
 * resolucoes diferentes sem precisar de SDL2_ttf ou de assets externos. */
#define OSD_MARGEM_EXTERNA_FRAC 0.025
#define OSD_PADDING_FRAC 0.012
#define OSD_TEMPO_ALTURA_FRAC 0.026
#define OSD_ESPACO_TEMPO_BARRA_FRAC 0.008
#define OSD_BARRA_ALTURA_FRAC 0.009
#define OSD_ESPACO_BARRA_BOTAO_FRAC 0.014
#define OSD_BOTAO_LADO_FRAC 0.060
#define OSD_BOTAO_FOLGA_CLIQUE_FRAC 0.35
#define OSD_RAIO_PAINEL_FRAC 0.010
#define OSD_RAIO_BOTAO_FRAC 0.35

/* Bits dos sete segmentos: topo, superior-direito, inferior-direito,
 * base, inferior-esquerdo, superior-esquerdo e meio. */
static const unsigned char DIGITOS_7_SEGMENTOS[10] = {
    0x3f, 0x06, 0x5b, 0x4f, 0x66,
    0x6d, 0x7d, 0x07, 0x7f, 0x6f
};

typedef struct {
    SDL_Rect faixa;
    SDL_Rect tempo;
    SDL_Rect botao;
    SDL_Rect barra_track;
    int raio_painel;
    int raio_botao;
    int espaco_barra_botao;
} OsdLayout;

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

static OsdLayout osd_calcular_layout(const SdlVideo *video)
{
    OsdLayout l;
    int w = video->video_width;
    int h = video->video_height;

    int margem_externa = (int)(h * OSD_MARGEM_EXTERNA_FRAC);
    int padding = max_int(4, (int)(h * OSD_PADDING_FRAC));
    int tempo_altura = max_int(16, (int)(h * OSD_TEMPO_ALTURA_FRAC));
    int espaco_tempo_barra = max_int(5, (int)(h * OSD_ESPACO_TEMPO_BARRA_FRAC));
    int barra_altura = max_int(4, (int)(h * OSD_BARRA_ALTURA_FRAC));
    int espaco = max_int(6, (int)(h * OSD_ESPACO_BARRA_BOTAO_FRAC));
    int botao_lado = max_int(24, (int)(h * OSD_BOTAO_LADO_FRAC));

    int altura_painel = padding + tempo_altura + espaco_tempo_barra
                      + barra_altura + espaco + botao_lado + padding;

    l.faixa.x = margem_externa;
    l.faixa.w = w - 2 * margem_externa;
    l.faixa.h = altura_painel;
    l.faixa.y = h - margem_externa - altura_painel;
    /* Em uma altura logica pequena o painel poderia ultrapassar o topo
     * do video; nesse caso cola no topo em vez de sair da tela. */
    if (l.faixa.y < 0)
        l.faixa.y = 0;

    l.tempo.x = l.faixa.x + padding;
    l.tempo.y = l.faixa.y + padding;
    l.tempo.w = l.faixa.w - 2 * padding;
    l.tempo.h = tempo_altura;

    l.barra_track.x = l.faixa.x + padding;
    l.barra_track.w = l.faixa.w - 2 * padding;
    if (l.barra_track.w < 10)
        l.barra_track.w = 10;
    l.barra_track.h = barra_altura;
    l.barra_track.y = l.tempo.y + l.tempo.h + espaco_tempo_barra;

    l.botao.w = botao_lado;
    l.botao.h = botao_lado;
    l.botao.x = l.faixa.x + (l.faixa.w - botao_lado) / 2;
    l.botao.y = l.barra_track.y + l.barra_track.h + espaco;

    l.raio_painel = max_int(2, (int)(h * OSD_RAIO_PAINEL_FRAC));
    l.raio_botao = (int)(botao_lado * OSD_RAIO_BOTAO_FRAC);
    l.espaco_barra_botao = espaco;
    return l;
}

static void preencher_retangulo(SDL_Renderer *r, SDL_Rect rect,
                                Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha)
{
    if (rect.w <= 0 || rect.h <= 0)
        return;
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
    SDL_RenderFillRect(r, &rect);
}

/* Retangulo arredondado montado com retangulos e linhas, sem SDL_gfx. */
static void preencher_retangulo_arredondado(SDL_Renderer *r, SDL_Rect rect,
                                            int raio, Uint8 red, Uint8 green,
                                            Uint8 blue, Uint8 alpha)
{
    if (rect.w <= 0 || rect.h <= 0)
        return;
    if (raio <= 0 || raio * 2 > rect.w || raio * 2 > rect.h) {
        preencher_retangulo(r, rect, red, green, blue, alpha);
        return;
    }

    SDL_Rect centro = {rect.x + raio, rect.y, rect.w - 2 * raio, rect.h};
    SDL_Rect esquerda = {rect.x, rect.y + raio, raio, rect.h - 2 * raio};
    SDL_Rect direita = {rect.x + rect.w - raio, rect.y + raio,
                        raio, rect.h - 2 * raio};
    preencher_retangulo(r, centro, red, green, blue, alpha);
    preencher_retangulo(r, esquerda, red, green, blue, alpha);
    preencher_retangulo(r, direita, red, green, blue, alpha);

    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
    for (int dy = 0; dy < raio; dy++) {
        int dist_y = raio - dy;
        int dx = raio;
        while (dx > 0 && dx * dx + dist_y * dist_y > raio * raio)
            dx--;
        if (dx <= 0)
            continue;

        int topo_y = rect.y + dy;
        int base_y = rect.y + rect.h - 1 - dy;
        int x_direita = rect.x + rect.w - raio;

        SDL_RenderDrawLine(r, rect.x + raio - dx, topo_y,
                           rect.x + raio - 1, topo_y);
        SDL_RenderDrawLine(r, rect.x + raio - dx, base_y,
                           rect.x + raio - 1, base_y);
        SDL_RenderDrawLine(r, x_direita, topo_y, x_direita + dx - 1, topo_y);
        SDL_RenderDrawLine(r, x_direita, base_y, x_direita + dx - 1, base_y);
    }
}

static void desenhar_triangulo_preenchido(SDL_Renderer *renderer,
                                          SDL_Point p0, SDL_Point p1,
                                          SDL_Point p2)
{
    SDL_Point pts[3] = {p0, p1, p2};
    for (int i = 1; i < 3; i++) {
        SDL_Point chave = pts[i];
        int j = i - 1;
        while (j >= 0 && pts[j].y > chave.y) {
            pts[j + 1] = pts[j];
            j--;
        }
        pts[j + 1] = chave;
    }

    SDL_Point a = pts[0], b = pts[1], c = pts[2];
    if (a.y == c.y)
        return;

    for (int y = a.y; y <= c.y; y++) {
        double t_ac = (double)(y - a.y) / (double)(c.y - a.y);
        int x_ac = a.x + (int)((c.x - a.x) * t_ac);
        int x_outro;

        if (y < b.y) {
            double t_ab = b.y == a.y ? 0.0
                : (double)(y - a.y) / (double)(b.y - a.y);
            x_outro = a.x + (int)((b.x - a.x) * t_ab);
        } else {
            double t_bc = c.y == b.y ? 0.0
                : (double)(y - b.y) / (double)(c.y - b.y);
            x_outro = b.x + (int)((c.x - b.x) * t_bc);
        }

        int x_min = x_ac < x_outro ? x_ac : x_outro;
        int x_max = x_ac > x_outro ? x_ac : x_outro;
        SDL_RenderDrawLine(renderer, x_min, y, x_max, y);
    }
}

static void desenhar_digito(SDL_Renderer *r, int x, int y, int largura,
                            int altura, int espessura, unsigned char segmentos)
{
    int meio = (altura - 3 * espessura) / 2;
    if (meio < 1)
        meio = 1;

    SDL_Rect partes[7] = {
        {x + espessura, y, largura - 2 * espessura, espessura},
        {x + largura - espessura, y + espessura, espessura, meio},
        {x + largura - espessura, y + 2 * espessura + meio, espessura, meio},
        {x + espessura, y + 2 * espessura + 2 * meio,
         largura - 2 * espessura, espessura},
        {x, y + 2 * espessura + meio, espessura, meio},
        {x, y + espessura, espessura, meio},
        {x + espessura, y + espessura + meio,
         largura - 2 * espessura, espessura}
    };

    for (int i = 0; i < 7; i++) {
        if (segmentos & (1u << i))
            preencher_retangulo(r, partes[i], 255, 255, 255, 235);
    }
}

static int largura_texto_7seg(const char *texto, int altura)
{
    int largura_digito = (altura * 5) / 8;
    int espaco = max_int(2, altura / 8);
    int largura = 0;

    for (const char *p = texto; *p; p++) {
        if (*p >= '0' && *p <= '9')
            largura += largura_digito + espaco;
        else if (*p == ':')
            largura += altura / 4 + espaco;
        else if (*p == '/')
            largura += altura / 3 + espaco;
        else
            largura += altura / 4 + espaco;
    }
    return largura > 0 ? largura - espaco : 0;
}

static void desenhar_texto_7seg(SDL_Renderer *r, const char *texto,
                               SDL_Rect area)
{
    int altura = area.h;
    int largura_digito = (altura * 5) / 8;
    int espessura = max_int(2, altura / 8);
    int espaco = max_int(2, altura / 8);
    int x = area.x + (area.w - largura_texto_7seg(texto, altura)) / 2;

    for (const char *p = texto; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            desenhar_digito(r, x, area.y, largura_digito, altura,
                            espessura, DIGITOS_7_SEGMENTOS[*p - '0']);
            x += largura_digito + espaco;
        } else if (*p == ':') {
            int lado = max_int(2, espessura / 2);
            SDL_Rect ponto1 = {x, area.y + altura / 3, lado, lado};
            SDL_Rect ponto2 = {x, area.y + (altura * 2) / 3, lado, lado};
            preencher_retangulo(r, ponto1, 255, 255, 255, 235);
            preencher_retangulo(r, ponto2, 255, 255, 255, 235);
            x += altura / 4 + espaco;
        } else if (*p == '/') {
            int largura_barra = altura / 3;
            SDL_SetRenderDrawColor(r, 255, 255, 255, 235);
            for (int i = 0; i < espessura; i++) {
                SDL_RenderDrawLine(r, x + i, area.y + altura - espessura,
                                   x + largura_barra - espessura + i,
                                   area.y + espessura);
            }
            x += largura_barra + espaco;
        } else {
            x += altura / 4 + espaco;
        }
    }
}

static void formatar_tempo(int frame, int total_frames, int fps,
                           char *destino, size_t tamanho)
{
    if (fps <= 0)
        fps = 30;

    uint64_t atual_segundos = frame > 0 ? (uint64_t)frame / (uint64_t)fps : 0;
    uint64_t total_segundos = total_frames > 0
        ? (uint64_t)total_frames / (uint64_t)fps : 0;
    bool mostrar_horas = atual_segundos >= 3600 || total_segundos >= 3600;

    char atual[20];
    char total[20];
    if (mostrar_horas) {
        snprintf(atual, sizeof atual, "%02llu:%02llu:%02llu",
                 (unsigned long long)(atual_segundos / 3600),
                 (unsigned long long)((atual_segundos / 60) % 60),
                 (unsigned long long)(atual_segundos % 60));
        snprintf(total, sizeof total, "%02llu:%02llu:%02llu",
                 (unsigned long long)(total_segundos / 3600),
                 (unsigned long long)((total_segundos / 60) % 60),
                 (unsigned long long)(total_segundos % 60));
    } else {
        snprintf(atual, sizeof atual, "%02llu:%02llu",
                 (unsigned long long)(atual_segundos / 60),
                 (unsigned long long)(atual_segundos % 60));
        snprintf(total, sizeof total, "%02llu:%02llu",
                 (unsigned long long)(total_segundos / 60),
                 (unsigned long long)(total_segundos % 60));
    }
    snprintf(destino, tamanho, "%s / %s", atual, total);
}

static void desenhar_icone_replay(SDL_Renderer *r, SDL_Rect caixa)
{
    int topo = caixa.y + caixa.h / 5;
    int base = caixa.y + caixa.h - caixa.h / 5;
    int centro_y = (topo + base) / 2;
    int barra_largura = max_int(2, caixa.w / 6);
    int barra_x = caixa.x + caixa.w / 4;
    SDL_Rect barra = {barra_x, topo, barra_largura, base - topo};
    int tri_esquerda = barra_x + barra_largura + caixa.w / 10;
    int tri_direita = caixa.x + caixa.w * 3 / 4;
    SDL_Point p0 = {tri_direita, topo};
    SDL_Point p1 = {tri_direita, base};
    SDL_Point p2 = {tri_esquerda, centro_y};

    preencher_retangulo(r, barra, 255, 255, 255, 235);
    desenhar_triangulo_preenchido(r, p0, p1, p2);
}

void osd_desenhar(SdlVideo *video, bool pausado, bool fim_do_video,
                  int frame_atual, int total_frames, int fps_video)
{
    if (!video || !video->renderer)
        return;

    SDL_Renderer *r = video->renderer;
    OsdLayout l = osd_calcular_layout(video);
    SDL_BlendMode modo_anterior = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(r, &modo_anterior);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    preencher_retangulo_arredondado(r, l.faixa, l.raio_painel, 0, 0, 0, 150);

    char texto_tempo[48];
    formatar_tempo(frame_atual, total_frames, fps_video,
                   texto_tempo, sizeof texto_tempo);
    desenhar_texto_7seg(r, texto_tempo, l.tempo);

    preencher_retangulo_arredondado(r, l.barra_track, l.barra_track.h / 2,
                                    255, 255, 255, 75);

    double fracao = 0.0;
    if (total_frames > 1)
        fracao = (double)frame_atual / (double)(total_frames - 1);
    if (fracao < 0.0)
        fracao = 0.0;
    if (fracao > 1.0)
        fracao = 1.0;

    SDL_Rect preenchido = l.barra_track;
    preenchido.w = (int)(l.barra_track.w * fracao);
    if (preenchido.w > 0) {
        int raio = l.barra_track.h / 2;
        if (raio * 2 > preenchido.w)
            raio = preenchido.w / 2;
        preencher_retangulo_arredondado(r, preenchido, raio,
                                        255, 255, 255, 225);
    }

    int lado_alca = max_int(6, l.barra_track.h * 3);
    SDL_Rect alca = {
        l.barra_track.x + preenchido.w - lado_alca / 2,
        l.barra_track.y + l.barra_track.h / 2 - lado_alca / 2,
        lado_alca,
        lado_alca
    };
    preencher_retangulo_arredondado(r, alca, lado_alca / 2,
                                    255, 255, 255, 240);

    preencher_retangulo_arredondado(r, l.botao, l.raio_botao,
                                    255, 255, 255, 55);

    if (fim_do_video) {
        desenhar_icone_replay(r, l.botao);
    } else if (pausado) {
        int topo = l.botao.y + l.botao.h / 5;
        int base = l.botao.y + l.botao.h - l.botao.h / 5;
        int esquerda = l.botao.x + l.botao.w * 2 / 5;
        int direita = l.botao.x + l.botao.w * 3 / 4;
        SDL_Point p0 = {esquerda, topo};
        SDL_Point p1 = {esquerda, base};
        SDL_Point p2 = {direita, (topo + base) / 2};
        desenhar_triangulo_preenchido(r, p0, p1, p2);
    } else {
        int barra_largura = max_int(2, l.botao.w / 5);
        int espaco_barras = l.botao.w / 6;
        int topo = l.botao.y + l.botao.h / 5;
        int altura = l.botao.h - 2 * (l.botao.h / 5);
        SDL_Rect b1 = {
            l.botao.x + l.botao.w / 2 - espaco_barras / 2 - barra_largura,
            topo, barra_largura, altura
        };
        SDL_Rect b2 = {
            l.botao.x + l.botao.w / 2 + espaco_barras / 2,
            topo, barra_largura, altura
        };
        preencher_retangulo(r, b1, 255, 255, 255, 235);
        preencher_retangulo(r, b2, 255, 255, 255, 235);
    }

    SDL_SetRenderDrawBlendMode(r, modo_anterior);
}

static bool ponto_no_retangulo(SDL_Rect rect, int x, int y)
{
    return x >= rect.x && x < rect.x + rect.w
        && y >= rect.y && y < rect.y + rect.h;
}

/* SDL_RenderSetLogicalSize() ja converte eventos do mouse para o espaco
 * logico no SDL2. Converter novamente aplicaria a escala duas vezes e faria
 * os cliques errarem o alvo quando a janela fosse menor que o video (4K).
 */
static void obter_coordenadas_logicas(int x_evento, int y_evento,
                                      int *x_logico, int *y_logico)
{
    *x_logico = x_evento;
    *y_logico = y_evento;
}

static int calcular_frame_da_barra(const OsdLayout *l, int x_logico,
                                   int total_frames)
{
    if (total_frames <= 1)
        return 0;

    double fracao = (double)(x_logico - l->barra_track.x)
                  / (double)l->barra_track.w;
    if (fracao < 0.0)
        fracao = 0.0;
    if (fracao > 1.0)
        fracao = 1.0;

    return (int)(fracao * (double)(total_frames - 1) + 0.5);
}

bool osd_frame_para_mouse(SdlVideo *video, int x_janela, int total_frames,
                          int *frame_destino)
{
    if (!video || !video->renderer || total_frames <= 0 || !frame_destino)
        return false;

    int x_logico = 0;
    int y_ignorado = 0;
    obter_coordenadas_logicas(x_janela, 0, &x_logico, &y_ignorado);
    OsdLayout l = osd_calcular_layout(video);
    *frame_destino = calcular_frame_da_barra(&l, x_logico, total_frames);
    return true;
}

OsdAcao osd_evento_mouse_down(SdlVideo *video, int x_janela, int y_janela,
                              int total_frames, bool fim_do_video,
                              int *frame_destino)
{
    if (!video || !video->renderer)
        return OSD_ACAO_NENHUMA;

    int x = 0;
    int y = 0;
    obter_coordenadas_logicas(x_janela, y_janela, &x, &y);
    OsdLayout l = osd_calcular_layout(video);

    int folga = (int)(l.botao.w * OSD_BOTAO_FOLGA_CLIQUE_FRAC);
    int folga_topo = folga < l.espaco_barra_botao
        ? folga : l.espaco_barra_botao;
    SDL_Rect area_botao = {
        l.botao.x - folga,
        l.botao.y - folga_topo,
        l.botao.w + 2 * folga,
        l.botao.h + folga_topo + folga
    };

    if (getenv("OSD_DEBUG")) {
        fprintf(stderr,
                "[osd] clique janela=(%d,%d) logico=(%d,%d) botao=(%d,%d,%d,%d)\n",
                x_janela, y_janela, x, y, l.botao.x, l.botao.y,
                l.botao.w, l.botao.h);
    }

    if (ponto_no_retangulo(area_botao, x, y))
        return fim_do_video ? OSD_ACAO_REPLAY : OSD_ACAO_PLAY_PAUSE;

    int folga_barra = max_int(4, l.barra_track.h * 2);
    SDL_Rect area_barra = {
        l.barra_track.x,
        l.barra_track.y - folga_barra,
        l.barra_track.w,
        l.barra_track.h + folga_barra
    };
    if (total_frames > 1 && frame_destino
        && ponto_no_retangulo(area_barra, x, y)) {
        *frame_destino = calcular_frame_da_barra(&l, x, total_frames);
        return OSD_ACAO_SEEK;
    }

    return OSD_ACAO_NENHUMA;
}
