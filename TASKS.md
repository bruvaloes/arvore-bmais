# Divisão de tarefas

Prazo final: **16/12/2026** (19 dias a partir de 27/11/2026).

## Entrega 1 — Recuperação do arquivo (6,0 pts)
**Responsável principal: Bruna (@bruvaloes)**

- [x] Estudar a implementação de árvore B+ fornecida pelo professor (funções de
      busca/percurso) e colocá-la em `src/btree/`.
- [x] Escrever um programa (`src/recovery/recovery.c`) que:
  - abre `arquivo.dat`;
  - percorre as chaves sequencialmente a partir de 0 (busca exata por chave,
    incrementando até não achar mais);
  - escreve os bytes recuperados, em ordem, em um novo arquivo `.yuv420p`.
- [x] Validar o resultado reproduzindo o `.yuv` gerado com o player de exemplo
      do professor (o que roda em yuv420p puro) e comparando visualmente/pelo
      tamanho do arquivo com o vídeo de exemplo original.

**Entregável:** `recovery` funcionando + instruções de uso no README.

## Entrega 2 — Player simples lendo direto da árvore B+ (+2,0 → 8,0 pts)
**Responsável: Pedro (@Pedroqueiroz2)**

- [x] Expor uma função `btree_get_frame(arvore, indice_do_frame)` que, dado o
      índice do frame, calcula as chaves correspondentes (frame = vários
      blocos/chaves, dependendo de como o professor fragmentou os dados) e
      busca-os diretamente na árvore B+, sem passar por arquivo intermediário.
- [x] Criar `src/player/player.c` com SDL2:
  - inicializar janela/renderer/texture no formato `SDL_PIXELFORMAT_IYUV` (ou
    `YV12`) para 3840x2160;
  - loop principal: a cada frame, chamar `btree_get_frame`, copiar para a
    textura (`SDL_UpdateYUVTexture`) e apresentar na tela;
  - manter a taxa de 30 fps (ex. `SDL_Delay` calculado).
- [x] Testar reprodução linear do início ao fim do vídeo.

**Entregável:** `player` reproduzindo o vídeo completo direto da árvore B+.

## Entrega 3 — Funcionalidades extras (+2,0 → 10,0 pts)
**Responsável: Gabriela (@gabrielabrf)**

Controles de reprodução:
- [x] Pausar/retomar (tecla espaço).
- [x] Avançar e retroceder frame a frame e em saltos (setas, PageUp/PageDown).
- [x] Alterar taxa de quadros em tempo real (ex. teclas `+`/`-`).
- [x] Reprodução em ordem inversa (tecla `I`, decrementa o índice do frame).

Desempenho e filtros:
- [x] Implementar uma tabela de dispersão (hash table) que faz cache dos
      frames/blocos já lidos da árvore B+, para acelerar retrocesso e
      repetição de frames (chave → ponteiro para os dados em memória, com
      política simples de eviction, ex. LRU por tamanho máximo).
- [x] Implementar ao menos um filtro de imagem simples sobre o frame YUV antes
      de enviar para a textura (ex. escala de cinza — zera U/V, inversão de
      cores, blur simples). Tecla para ativar/desativar o filtro.

**Entregável:** player final com todos os controles + relatório curto em
`docs/` descrevendo o que foi implementado (útil para a apresentação/entrega).

## Entrega extra — Overlay OSD (estilo mpv)
**Responsáveis: Bruna (@bruvaloes) + Rauana (@rauana-carvalho)**

- [x] Overlay desenhado só com primitivas SDL2 (sem SDL_ttf): barra de
      progresso, botão play/pause, tempo em mm:ss/hh:mm:ss e ícone de replay
      ao fim do vídeo.
- [x] Auto-hide do OSD após ociosidade, com clique/arraste na barra para buscar.
- [x] Transição suave (crossfade) entre os filtros YUV ao trocar com `F`.
- [x] Cache LRU com capacidade configurável via `PLAYER_CACHE_FRAMES`.

**Entregável:** overlay funcional, documentado em
[docs/osd-implementacao.md](docs/osd-implementacao.md).

## Cronograma sugerido

| Data | Marco |
|---|---|
| 27/11 – 03/12 | Setup do repo, estudo do código da árvore B+, Entrega 1 pronta |
| 04/12 – 08/12 | Entrega 2 pronta (player simples funcionando) |
| 09/12 – 13/12 | Entrega 3 (controles + hash + filtros) |
| 14/12 – 15/12 | Testes finais, gravação de demo, relatório |
| 16/12 | Entrega |

## Fluxo de trabalho no git

- Cada um trabalha em uma branch própria (`feature/recovery`,
  `feature/player-sdl`, `feature/player-controls`, `feature/hash-filtros`).
- Abram Pull Request para `main` e peçam revisão de pelo menos 1 colega antes
  de dar merge.
- Commits pequenos e descritivos.
