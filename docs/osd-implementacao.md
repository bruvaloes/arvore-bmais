# Implementacao do OSD do player

## Controles visuais

O OSD e desenhado por `src/player/osd.c` sobre a textura YUV ja renderizada e
antes de `SDL_RenderPresent()`. Ele contem:

- barra de progresso e marcador da posicao atual;
- tempo atual / duracao total (`mm:ss`, ou `hh:mm:ss` em videos longos);
- botao de play/pause, que troca para o icone de replay no fim da reproducao.

O tempo usa os 30 fps originais do arquivo. Alterar a velocidade com `+` e `-`
muda a velocidade de playback, mas nao altera a duracao temporal representada
na barra.

## Texto sem dependencia nova

Os caracteres numericos, `:` e `/` sao desenhados com retangulos e linhas do
proprio SDL2. Os digitos usam sete segmentos. Assim, o projeto continua
precisando apenas de SDL2; nao precisa instalar SDL2_ttf nem distribuir fontes.

## Mouse e ocultacao automatica

Mover o mouse ou pressionar uma tecla revela o OSD e reinicia o temporizador de
inatividade. Depois de 3 segundos sem atividade, o OSD e removido da
renderizacao. No instante em que a reproducao chega ao limite, ele e mostrado
novamente para apresentar o controle de replay.

Um clique na barra inicia o scrub e pausa o player. Enquanto o botao esquerdo
continua pressionado, o movimento horizontal do mouse atualiza o frame-alvo.
As coordenadas sao convertidas para o espaco logico do renderer e limitadas ao
primeiro/ultimo frame quando o cursor ultrapassa as pontas. Soltar o botao
encerra o arraste, mantendo o player pausado.

## Replay e reproducao inversa

No fim da reproducao normal, o replay volta ao frame `0` e retoma a execucao.
Quando a reproducao inversa chega ao frame `0`, o replay retorna ao ultimo
frame e continua no sentido inverso. Isso preserva o sentido selecionado pelo
atalho `I`.

## Descoberta da quantidade de frames

A quantidade total ja e descoberta na abertura por busca exponencial seguida
de busca binaria, antes de mostrar o primeiro frame. A sondagem le diretamente
da arvore B+ e mantem apenas o frame `0` no cache para o primeiro desenho; os
frames intermediarios usados na busca nao ocupam o cache de playback nem
alteram suas estatisticas.

A busca ainda precisa ler frames completos para confirmar cada indice. Uma
melhoria futura seria adicionar a arvore uma operacao leve de consulta de
existencia/intervalo de chaves, evitando carregar 12,4 MB por sondagem.

## Testes

`make test` executa os testes de recuperacao, leitura de frames, cache e OSD.
O teste do OSD cobre desenho em diferentes estados, tempos acima de uma hora,
clique na barra e nos botoes, mapeamento do arraste e limites do video. Para
executa-lo com o backend SDL2 real, e necessario ter SDL2 de desenvolvimento
instalado; o teste configura o driver `dummy` para nao abrir uma janela visivel.


## Correcao de coordenadas do mouse (SDL2)

`SDL_RenderSetLogicalSize()` ja faz o SDL2 entregar `event.motion.x/y` e
`event.button.x/y` no sistema de coordenadas logicas do renderer. Portanto,
nao se deve aplicar `SDL_RenderWindowToLogical()` novamente nesses eventos.
A conversao duplicada deslocava o clique e impedia que a barra e o botao
fossem acionados quando a janela era exibida em escala menor que 3840x2160.

O OSD agora usa diretamente as coordenadas recebidas nos eventos. Os testes
tambem calculam os pontos de clique no espaco logico.
