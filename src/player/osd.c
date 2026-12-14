#include "osd.h"

#define OSD_MARGEM_FRAC 0.02
#define OSD_ALTURA_FAIXA_FRAC 0.07
#define OSD_BOTAO_FRAC 0.85
#define OSD_ESPACO_BOTAO_BARRA_FRAC 0.015
#define OSD_BARRA_ALTURA_FRAC 0.10

typedef struct {
    SDL_Rect faixa;
    SDL_Rect botao;
    SDL_Rect barra_track;
} OsdLayout;

static OsdLayout osd_calcular_layout(const SdlVideo *video)
{
    OsdLayout l;
    int w = video->video_width;
    int h = video->video_height;
    int margem = (int)(h * OSD_MARGEM_FRAC);
    int altura_faixa = (int)(h * OSD_ALTURA_FAIXA_FRAC);

    l.faixa.x = 0;
    l.faixa.y = h - altura_faixa;
    l.faixa.w = w;
    l.faixa.h = altura_faixa;

    int botao_lado = (int)(altura_faixa * OSD_BOTAO_FRAC);
    l.botao.x = margem;
    l.botao.y = l.faixa.y + (altura_faixa - botao_lado) / 2;
    l.botao.w = botao_lado;
    l.botao.h = botao_lado;

    int espaco = (int)(h * OSD_ESPACO_BOTAO_BARRA_FRAC);
    int barra_altura = (int)(altura_faixa * OSD_BARRA_ALTURA_FRAC);
    if (barra_altura < 4)
        barra_altura = 4;

    l.barra_track.x = l.botao.x + l.botao.w + espaco;
    l.barra_track.w = (w - margem) - l.barra_track.x;
    if (l.barra_track.w < 10)
        l.barra_track.w = 10;
    l.barra_track.h = barra_altura;
    l.barra_track.y = l.faixa.y + (altura_faixa - barra_altura) / 2;

    return l;
}

static void preencher_retangulo(SDL_Renderer *r, SDL_Rect rect,
                                Uint8 red, Uint8 g, Uint8 b, Uint8 a)
{
    SDL_SetRenderDrawColor(r, red, g, b, a);
    SDL_RenderFillRect(r, &rect);
}

/* Preenche um triangulo arbitrario varrendo uma linha horizontal por
 * cada altura de y entre os 3 vertices, sem depender de SDL_RenderGeometry
 * (adicionado so no SDL 2.0.18) nem de nenhuma lib externa de texto/forma. */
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
            double t_ab = (b.y == a.y) ? 0.0 : (double)(y - a.y) / (double)(b.y - a.y);
            x_outro = a.x + (int)((b.x - a.x) * t_ab);
        } else {
            double t_bc = (c.y == b.y) ? 0.0 : (double)(y - b.y) / (double)(c.y - b.y);
            x_outro = b.x + (int)((c.x - b.x) * t_bc);
        }

        int x_min = x_ac < x_outro ? x_ac : x_outro;
        int x_max = x_ac > x_outro ? x_ac : x_outro;
        SDL_RenderDrawLine(renderer, x_min, y, x_max, y);
    }
}

void osd_init(OsdEstado *osd)
{
    if (osd)
        osd->arrastando_barra = false;
}

void osd_desenhar(SdlVideo *video, bool pausado, int frame_atual,
                  int total_frames)
{
    if (!video || !video->renderer)
        return;

    SDL_Renderer *r = video->renderer;
    OsdLayout l = osd_calcular_layout(video);

    SDL_BlendMode modo_anterior;
    SDL_GetRenderDrawBlendMode(r, &modo_anterior);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    preencher_retangulo(r, l.faixa, 0, 0, 0, 140);

    preencher_retangulo(r, l.botao, 255, 255, 255, 50);
    if (pausado) {
        int topo = l.botao.y + l.botao.h / 5;
        int base = l.botao.y + l.botao.h - l.botao.h / 5;
        int esquerda = l.botao.x + l.botao.w * 2 / 5;
        int direita = l.botao.x + l.botao.w * 3 / 4;
        SDL_Point p0 = {esquerda, topo};
        SDL_Point p1 = {esquerda, base};
        SDL_Point p2 = {direita, (topo + base) / 2};
        SDL_SetRenderDrawColor(r, 255, 255, 255, 235);
        desenhar_triangulo_preenchido(r, p0, p1, p2);
    } else {
        int barra_largura = l.botao.w / 5;
        int espaco = l.botao.w / 6;
        int topo = l.botao.y + l.botao.h / 5;
        int altura = l.botao.h - 2 * (l.botao.h / 5);
        SDL_Rect b1 = {l.botao.x + l.botao.w / 2 - espaco / 2 - barra_largura,
                       topo, barra_largura, altura};
        SDL_Rect b2 = {l.botao.x + l.botao.w / 2 + espaco / 2,
                       topo, barra_largura, altura};
        preencher_retangulo(r, b1, 255, 255, 255, 235);
        preencher_retangulo(r, b2, 255, 255, 255, 235);
    }

    preencher_retangulo(r, l.barra_track, 255, 255, 255, 70);

    double fracao = 0.0;
    if (total_frames > 1)
        fracao = (double)frame_atual / (double)(total_frames - 1);
    if (fracao < 0.0)
        fracao = 0.0;
    if (fracao > 1.0)
        fracao = 1.0;

    SDL_Rect preenchido = l.barra_track;
    preenchido.w = (int)(l.barra_track.w * fracao);
    preencher_retangulo(r, preenchido, 255, 255, 255, 220);

    int lado_alca = l.barra_track.h * 3;
    SDL_Rect alca;
    alca.w = lado_alca;
    alca.h = lado_alca;
    alca.x = l.barra_track.x + preenchido.w - lado_alca / 2;
    alca.y = l.barra_track.y + l.barra_track.h / 2 - lado_alca / 2;
    preencher_retangulo(r, alca, 255, 255, 255, 235);

    SDL_SetRenderDrawBlendMode(r, modo_anterior);
}

static bool ponto_no_retangulo(SDL_Rect rect, int x, int y)
{
    return x >= rect.x && x < rect.x + rect.w
        && y >= rect.y && y < rect.y + rect.h;
}

static void mapear_para_logico(SdlVideo *video, int x_janela, int y_janela,
                               int *x_logico, int *y_logico)
{
    float lx = 0.0f, ly = 0.0f;
    SDL_RenderWindowToLogical(video->renderer, x_janela, y_janela, &lx, &ly);
    *x_logico = (int)lx;
    *y_logico = (int)ly;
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

OsdAcao osd_evento_mouse_down(OsdEstado *osd, SdlVideo *video,
                              int x_janela, int y_janela,
                              int total_frames, int *frame_destino)
{
    if (!osd || !video)
        return OSD_ACAO_NENHUMA;

    int x, y;
    mapear_para_logico(video, x_janela, y_janela, &x, &y);
    OsdLayout l = osd_calcular_layout(video);

    if (ponto_no_retangulo(l.botao, x, y))
        return OSD_ACAO_PLAY_PAUSE;

    SDL_Rect area_clique = l.faixa;
    area_clique.x = l.barra_track.x;
    area_clique.w = l.barra_track.w;
    if (total_frames > 1 && ponto_no_retangulo(area_clique, x, y)) {
        osd->arrastando_barra = true;
        if (frame_destino)
            *frame_destino = calcular_frame_da_barra(&l, x, total_frames);
        return OSD_ACAO_SEEK;
    }

    return OSD_ACAO_NENHUMA;
}

bool osd_evento_mouse_move(const OsdEstado *osd, SdlVideo *video,
                           int x_janela, int y_janela,
                           int total_frames, int *frame_destino)
{
    if (!osd || !osd->arrastando_barra || !video)
        return false;

    int x, y;
    mapear_para_logico(video, x_janela, y_janela, &x, &y);
    OsdLayout l = osd_calcular_layout(video);

    if (frame_destino)
        *frame_destino = calcular_frame_da_barra(&l, x, total_frames);
    return true;
}

void osd_evento_mouse_up(OsdEstado *osd)
{
    if (osd)
        osd->arrastando_barra = false;
}
