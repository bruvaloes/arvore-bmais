#include "sdl_video.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

static void calcular_tamanho_janela(int video_w, int video_h,
                                    int *win_w, int *win_h)
{
    *win_w = video_w;
    *win_h = video_h;

    SDL_Rect bounds;
    if (SDL_GetDisplayUsableBounds(0, &bounds) != 0)
        return;

    int max_w = (bounds.w * 85) / 100;
    int max_h = (bounds.h * 85) / 100;
    if (max_w <= 0 || max_h <= 0)
        return;

    if (*win_w > max_w || *win_h > max_h) {
        double scale_w = (double)max_w / (double)video_w;
        double scale_h = (double)max_h / (double)video_h;
        double scale = scale_w < scale_h ? scale_w : scale_h;
        *win_w = (int)((double)video_w * scale);
        *win_h = (int)((double)video_h * scale);
        if (*win_w < 320)
            *win_w = 320;
        if (*win_h < 180)
            *win_h = 180;
    }
}

bool sdl_video_init(SdlVideo *video, const char *titulo,
                    int video_width, int video_height)
{
    if (!video || video_width <= 0 || video_height <= 0
        || (video_width % 2) != 0 || (video_height % 2) != 0) {
        fprintf(stderr, "Dimensoes invalidas para yuv420p: %dx%d\n",
                video_width, video_height);
        return false;
    }

    memset(video, 0, sizeof *video);
    video->video_width = video_width;
    video->video_height = video_height;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
        return false;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");

    int win_w = video_width;
    int win_h = video_height;
    calcular_tamanho_janela(video_width, video_height, &win_w, &win_h);

    video->window = SDL_CreateWindow(titulo ? titulo : "Arvore B+ YUV420P Player",
                                     SDL_WINDOWPOS_CENTERED,
                                     SDL_WINDOWPOS_CENTERED,
                                     win_w,
                                     win_h,
                                     SDL_WINDOW_RESIZABLE);
    if (!video->window) {
        fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
        sdl_video_destroy(video);
        return false;
    }

    video->renderer = SDL_CreateRenderer(video->window, -1,
                                         SDL_RENDERER_ACCELERATED);
    if (!video->renderer) {
        video->renderer = SDL_CreateRenderer(video->window, -1,
                                             SDL_RENDERER_SOFTWARE);
    }
    if (!video->renderer) {
        fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
        sdl_video_destroy(video);
        return false;
    }

    /* O OSD (osd.c) assume que os eventos de mouse ja chegam em coordenadas
     * logicas por causa disso; se a chamada falhar, cliques no OSD vao
     * acertar o alvo errado sempre que a janela nao estiver no tamanho
     * nativo do video, entao trata a falha como fatal em vez de so avisar. */
    if (SDL_RenderSetLogicalSize(video->renderer, video_width, video_height) != 0) {
        fprintf(stderr, "SDL_RenderSetLogicalSize falhou: %s\n", SDL_GetError());
        sdl_video_destroy(video);
        return false;
    }

    video->texture = SDL_CreateTexture(video->renderer,
                                       SDL_PIXELFORMAT_IYUV,
                                       SDL_TEXTUREACCESS_STREAMING,
                                       video_width,
                                       video_height);
    if (!video->texture) {
        fprintf(stderr, "SDL_CreateTexture falhou: %s\n", SDL_GetError());
        sdl_video_destroy(video);
        return false;
    }

    return true;
}

bool sdl_video_update_yuv420p(SdlVideo *video, const unsigned char *frame_data)
{
    if (!video || !video->texture || !frame_data)
        return false;

    size_t y_size = (size_t)video->video_width * (size_t)video->video_height;
    size_t uv_size = y_size / 4u;

    const unsigned char *y_plane = frame_data;
    const unsigned char *u_plane = frame_data + y_size;
    const unsigned char *v_plane = u_plane + uv_size;

    if (SDL_UpdateYUVTexture(video->texture,
                             NULL,
                             y_plane,
                             video->video_width,
                             u_plane,
                             video->video_width / 2,
                             v_plane,
                             video->video_width / 2) != 0) {
        fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
        return false;
    }

    return true;
}

bool sdl_video_renderizar_frame(SdlVideo *video)
{
    if (!video || !video->renderer || !video->texture)
        return false;

    if (SDL_RenderClear(video->renderer) != 0
        || SDL_RenderCopy(video->renderer, video->texture, NULL, NULL) != 0) {
        fprintf(stderr, "Erro ao renderizar frame: %s\n", SDL_GetError());
        return false;
    }

    return true;
}

bool sdl_video_apresentar(SdlVideo *video)
{
    if (!video || !video->renderer)
        return false;

    SDL_RenderPresent(video->renderer);
    return true;
}

void sdl_video_set_title(SdlVideo *video, const char *titulo)
{
    if (video && video->window && titulo)
        SDL_SetWindowTitle(video->window, titulo);
}

void sdl_video_destroy(SdlVideo *video)
{
    if (!video)
        return;

    if (video->texture)
        SDL_DestroyTexture(video->texture);
    if (video->renderer)
        SDL_DestroyRenderer(video->renderer);
    if (video->window)
        SDL_DestroyWindow(video->window);

    memset(video, 0, sizeof *video);
    SDL_Quit();
}
