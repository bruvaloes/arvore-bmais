#ifndef SDL_VIDEO_H
#define SDL_VIDEO_H

#include <stdbool.h>

#if defined(__has_include)
#  if __has_include(<SDL2/SDL.h>)
#    include <SDL2/SDL.h>
#  else
#    include <SDL.h>
#  endif
#else
#  include <SDL2/SDL.h>
#endif

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    int video_width;
    int video_height;
} SdlVideo;

bool sdl_video_init(SdlVideo *video, const char *titulo,
                    int video_width, int video_height);
bool sdl_video_update_yuv420p(SdlVideo *video, const unsigned char *frame_data);

/* Limpa o back buffer e copia a textura do frame atual para ele, sem
 * apresentar na tela. Chamar sdl_video_apresentar() depois (com
 * qualquer desenho extra, como o overlay, feito entre as duas). */
bool sdl_video_renderizar_frame(SdlVideo *video);

/* Apresenta o back buffer (ja preenchido por sdl_video_renderizar_frame
 * e, opcionalmente, por desenhos extras) na janela. */
bool sdl_video_apresentar(SdlVideo *video);

void sdl_video_set_title(SdlVideo *video, const char *titulo);
void sdl_video_destroy(SdlVideo *video);

#endif
