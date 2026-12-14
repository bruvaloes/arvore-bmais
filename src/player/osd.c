#include "osd.h"

#include <math.h>

/* Espaco entre a borda do video e o painel do overlay. */
#define OSD_MARGEM_EXTERNA_FRAC 0.025

/* Espacamento interno do painel (entre suas bordas e a barra/botao). */
#define OSD_PADDING_FRAC 0.012

#define OSD_BARRA_ALTURA_FRAC 0.009
#define OSD_ESPACO_BARRA_BOTAO_FRAC 0.014
#define OSD_BOTAO_LADO_FRAC 0.065

/* Area de clique do botao e maior que o desenho dele, pra facilitar
 * acertar o clique sem precisar de pixel perfeito. */
#define OSD_BOTAO_FOLGA_CLIQUE_FRAC 0.35

#define OSD_RAIO_PAINEL_FRAC 0.010
#define OSD_RAIO_BOTAO_FRAC 0.35  /* fracao do lado do botao */
#define OSD_RAIO_BARRA_FRAC 0.5   /* fracao da altura da barra (pontas arredondadas) */

typedef struct {
    SDL_Rect faixa;
    SDL_Rect botao;
    SDL_Rect barra_track;
    int raio_painel;
    int raio_botao;
    int espaco_barra_botao;
} OsdLayout;

static OsdLayout osd_calcular_layout(const SdlVideo *video)
{
    OsdLayout l;
    int w = video->video_width;
    int h = video->video_height;

    int margem_externa = (int)(h * OSD_MARGEM_EXTERNA_FRAC);
    int padding = (int)(h * OSD_PADDING_FRAC);
    int barra_altura = (int)(h * OSD_BARRA_ALTURA_FRAC);
    if (barra_altura < 4)
        barra_altura = 4;
    int espaco = (int)(h * OSD_ESPACO_BARRA_BOTAO_FRAC);
    int botao_lado = (int)(h * OSD_BOTAO_LADO_FRAC);

    int altura_painel = padding + barra_altura + espaco + botao_lado + padding;

    l.faixa.x = margem_externa;
    l.faixa.w = w - 2 * margem_externa;
    l.faixa.h = altura_painel;
    l.faixa.y = h - margem_externa - altura_painel;

    l.barra_track.x = l.faixa.x + padding;
    l.barra_track.w = l.faixa.w - 2 * padding;
    if (l.barra_track.w < 10)
        l.barra_track.w = 10;
    l.barra_track.h = barra_altura;
    l.barra_track.y = l.faixa.y + padding;

    l.botao.w = botao_lado;
    l.botao.h = botao_lado;
    l.botao.x = l.faixa.x + (l.faixa.w - botao_lado) / 2;
    l.botao.y = l.barra_track.y + l.barra_track.h + espaco;

    l.raio_painel = (int)(h * OSD_RAIO_PAINEL_FRAC);
    l.raio_botao = (int)(botao_lado * OSD_RAIO_BOTAO_FRAC);
    l.espaco_barra_botao = espaco;

    return l;
}

static void preencher_retangulo(SDL_Renderer *r, SDL_Rect rect,
                                Uint8 red, Uint8 g, Uint8 b, Uint8 a)
{
    SDL_SetRenderDrawColor(r, red, g, b, a);
    SDL_RenderFillRect(r, &rect);
}

/* Preenche um retangulo com cantos arredondados: um retangulo central
 * (largura total, altura menos os raios) + duas faixas laterais
 * (altura do meio, so nas bordas) + 4 quadrantes de circulo nos
 * cantos, calculados por varredura de linha (sem depender de
 * SDL_RenderGeometry nem de nenhuma lib de desenho externa). As pecas
 * nao se sobrepoem, para nao escurecer a cor em dobro com blend. */
static void preencher_retangulo_arredondado(SDL_Renderer *r, SDL_Rect rect,
                                            int raio, Uint8 red, Uint8 g,
                                            Uint8 b, Uint8 a)
{
    if (raio <= 0 || raio * 2 > rect.w || raio * 2 > rect.h) {
        preencher_retangulo(r, rect, red, g, b, a);
        return;
    }

    SDL_Rect centro = {rect.x + raio, rect.y, rect.w - 2 * raio, rect.h};
    SDL_Rect esquerda = {rect.x, rect.y + raio, raio, rect.h - 2 * raio};
    SDL_Rect direita = {rect.x + rect.w - raio, rect.y + raio, raio,
                        rect.h - 2 * raio};
    preencher_retangulo(r, centro, red, g, b, a);
    preencher_retangulo(r, esquerda, red, g, b, a);
    preencher_retangulo(r, direita, red, g, b, a);

    SDL_SetRenderDrawColor(r, red, g, b, a);
    for (int dy = 0; dy < raio; dy++) {
        int dist_y = raio - dy;
        int dx = (int)sqrt((double)(raio * raio - dist_y * dist_y));
        if (dx <= 0)
            continue;

        int topo_y = rect.y + dy;
        int base_y = rect.y + rect.h - 1 - dy;
        int x_direita = rect.x + rect.w - raio;

        SDL_RenderDrawLine(r, rect.x + raio - dx, topo_y, rect.x + raio - 1, topo_y);
        SDL_RenderDrawLine(r, rect.x + raio - dx, base_y, rect.x + raio - 1, base_y);
        SDL_RenderDrawLine(r, x_direita, topo_y, x_direita + dx - 1, topo_y);
        SDL_RenderDrawLine(r, x_direita, base_y, x_direita + dx - 1, base_y);
    }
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

/* Desenha um icone circular de "replay": um anel grosso (quase um C),
 * preenchido pixel a pixel, com uma seta na mesma espessura do anel
 * saindo tangente numa das pontas (parece "voar" do anel, como o
 * icone classico de refresh/redo). */
static void desenhar_icone_replay(SDL_Renderer *r, SDL_Rect caixa)
{
    int cx = caixa.x + caixa.w / 2;
    int cy = caixa.y + caixa.h / 2;
    int raio_ext = (caixa.w < caixa.h ? caixa.w : caixa.h) / 2;
    int raio_int = raio_ext * 55 / 100;
    double largura_anel = (double)(raio_ext - raio_int);

    const double gap_centro = 270.0;  /* topo */
    const double gap_meia_largura = 18.0;
    const double gap_ini = gap_centro - gap_meia_largura;
    const double gap_fim = gap_centro + gap_meia_largura;

    SDL_SetRenderDrawColor(r, 255, 255, 255, 235);

    for (int dy = -raio_ext; dy <= raio_ext; dy++) {
        for (int dx = -raio_ext; dx <= raio_ext; dx++) {
            int dist2 = dx * dx + dy * dy;
            if (dist2 > raio_ext * raio_ext || dist2 < raio_int * raio_int)
                continue;
            double ang = atan2((double)dy, (double)dx) * 180.0 / M_PI;
            double ang_mod = fmod(ang + 360.0, 360.0);
            if (ang_mod >= gap_ini && ang_mod <= gap_fim)
                continue;
            SDL_RenderDrawPoint(r, cx + dx, cy + dy);
        }
    }

    /* Seta na ponta do anel que fica em gap_fim (sentido horario),
     * com a mesma espessura radial do anel, "continuando" o traco. */
    double theta = gap_fim * M_PI / 180.0;
    double raio_centro = (raio_int + raio_ext) / 2.0;
    double px = cx + raio_centro * cos(theta);
    double py = cy + raio_centro * sin(theta);
    double tx = -sin(theta), ty = cos(theta); /* tangente, sentido horario */
    double nx = cos(theta), ny = sin(theta);  /* radial, pra fora */

    double comprimento = largura_anel * 2.6;
    double meia_largura = largura_anel * 1.3;

    double ponta_x = px + tx * comprimento * 0.6;
    double ponta_y = py + ty * comprimento * 0.6;
    double base_x = px - tx * comprimento * 0.4;
    double base_y = py - ty * comprimento * 0.4;

    SDL_Point p_ponta = {(int)ponta_x, (int)ponta_y};
    SDL_Point p_esq = {(int)(base_x + nx * meia_largura), (int)(base_y + ny * meia_largura)};
    SDL_Point p_dir = {(int)(base_x - nx * meia_largura), (int)(base_y - ny * meia_largura)};
    desenhar_triangulo_preenchido(r, p_ponta, p_esq, p_dir);
}

void osd_desenhar(SdlVideo *video, bool pausado, bool fim_do_video,
                  int frame_atual, int total_frames)
{
    if (!video || !video->renderer)
        return;

    SDL_Renderer *r = video->renderer;
    OsdLayout l = osd_calcular_layout(video);

    SDL_BlendMode modo_anterior;
    SDL_GetRenderDrawBlendMode(r, &modo_anterior);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    preencher_retangulo_arredondado(r, l.faixa, l.raio_painel, 0, 0, 0, 140);

    /* Barra de progresso (cantos arredondados nas pontas). */
    preencher_retangulo_arredondado(r, l.barra_track, l.barra_track.h / 2,
                                    255, 255, 255, 70);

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
        int raio_preenchido = l.barra_track.h / 2;
        if (raio_preenchido * 2 > preenchido.w)
            raio_preenchido = preenchido.w / 2;
        preencher_retangulo_arredondado(r, preenchido, raio_preenchido,
                                        255, 255, 255, 220);
    }

    int lado_alca = l.barra_track.h * 3;
    SDL_Rect alca;
    alca.w = lado_alca;
    alca.h = lado_alca;
    alca.x = l.barra_track.x + preenchido.w - lado_alca / 2;
    alca.y = l.barra_track.y + l.barra_track.h / 2 - lado_alca / 2;
    preencher_retangulo_arredondado(r, alca, lado_alca / 2, 255, 255, 255, 235);

    /* Botao de play/pause/replay, centralizado abaixo da barra. */
    preencher_retangulo_arredondado(r, l.botao, l.raio_botao, 255, 255, 255, 50);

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
        SDL_SetRenderDrawColor(r, 255, 255, 255, 235);
        desenhar_triangulo_preenchido(r, p0, p1, p2);
    } else {
        int barra_largura = l.botao.w / 5;
        int espaco_barras = l.botao.w / 6;
        int topo = l.botao.y + l.botao.h / 5;
        int altura = l.botao.h - 2 * (l.botao.h / 5);
        SDL_Rect b1 = {l.botao.x + l.botao.w / 2 - espaco_barras / 2 - barra_largura,
                       topo, barra_largura, altura};
        SDL_Rect b2 = {l.botao.x + l.botao.w / 2 + espaco_barras / 2,
                       topo, barra_largura, altura};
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

OsdAcao osd_evento_mouse_down(SdlVideo *video, int x_janela, int y_janela,
                              int total_frames, bool fim_do_video,
                              int *frame_destino)
{
    if (!video)
        return OSD_ACAO_NENHUMA;

    int x, y;
    mapear_para_logico(video, x_janela, y_janela, &x, &y);
    OsdLayout l = osd_calcular_layout(video);

    SDL_Rect area_botao = l.botao;
    int folga = (int)(l.botao.w * OSD_BOTAO_FOLGA_CLIQUE_FRAC);
    int folga_topo = folga < l.espaco_barra_botao ? folga : l.espaco_barra_botao;
    area_botao.x -= folga;
    area_botao.y -= folga_topo;
    area_botao.w += 2 * folga;
    area_botao.h += folga_topo + folga;

    if (ponto_no_retangulo(area_botao, x, y))
        return fim_do_video ? OSD_ACAO_REPLAY : OSD_ACAO_PLAY_PAUSE;

    SDL_Rect area_clique = l.faixa;
    area_clique.x = l.barra_track.x;
    area_clique.w = l.barra_track.w;
    if (total_frames > 1 && ponto_no_retangulo(area_clique, x, y)) {
        if (frame_destino)
            *frame_destino = calcular_frame_da_barra(&l, x, total_frames);
        return OSD_ACAO_SEEK;
    }

    return OSD_ACAO_NENHUMA;
}
