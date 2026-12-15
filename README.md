# Recuperação de Vídeo Sem Compressão em Árvore B+

Repositório: https://github.com/bruvaloes/arvore-bmais

Trabalho de **Estrutura de Dados e Algoritmos II** — Segunda Avaliação (10,0 pontos).

**Prazo de entrega:** 16/12/2026

## Enunciado (resumo)

O arquivo `arquivo.dat` contém uma árvore B+ armazenando um vídeo sem compressão
no formato `yuv420p`, resolução **3840x2160**, **30 fps**. As chaves começam em
`0` e incrementam de 1 em 1, sequencialmente, cada uma guardando uma parte do
arquivo de vídeo. É fornecida uma implementação de árvore B+ em C para ler esse
arquivo.

### Critérios de pontuação

| Entrega | Pontos |
|---|---|
| Programa que percorre as chaves (a partir de 0) e recria o arquivo `yuv420p` a partir da árvore B+ | 6,0 |
| Player simples em SDL que lê os frames **diretamente** da árvore B+ (via busca por chave), sem recriar o arquivo primeiro | 8,0 |
| Player com funcionalidades extras (retroceder, outra taxa de quadros, exibição inversa, filtros de imagem, uso de tabela de dispersão, etc.) | 10,0 |

**Meta do grupo: 10,0 — player completo com funcionalidades extras.**

## Equipe

| Integrante | GitHub | Responsabilidade principal |
|---|---|---|
| Bruna Valoés | [@bruvaloes](https://github.com/bruvaloes) | Árvore B+ e programa `recovery` (Entrega 1); overlay OSD (play/pause, barra de progresso, replay) e transição suave entre filtros |
| Pedro Queiroz | [@Pedroqueiroz2](https://github.com/Pedroqueiroz2) | Player SDL2: leitura sob demanda (`btree_get_frame`), janela/renderer/textura IYUV 4K e loop de reprodução a 30 fps (Entrega 2) |
| Gabriela | [@gabrielabrf](https://github.com/gabrielabrf) | Controles de reprodução (play/pause, avançar/retroceder, FPS, modo inverso), cache LRU e filtros de imagem (escala de cinza/negativo) (Entrega 3) |
| Rauana Carvalho | [@rauana-carvalho](https://github.com/rauana-carvalho) | Indexação de frames e gerenciamento de estado de reprodução em `player.c`/`osd.c`, cache com capacidade configurável |

Veja a divisão detalhada e o cronograma em [TASKS.md](TASKS.md). A implementação
visual do player está descrita em [docs/osd-implementacao.md](docs/osd-implementacao.md).

## Estrutura do repositório

```
.
├── original/           # Material fornecido pelo professor (implementação da árvore B+, exemplo yuv420p)
│   └── arquivo.dat      # NÃO versionado (ver .gitignore) — grande demais para o git
├── src/
│   ├── btree/           # Implementação da árvore B+ (adaptada do material original)
│   ├── recovery/        # Entrega 1: reconstrói o arquivo .yuv a partir da árvore B+
│   └── player/          # Entregas 2 e 3: player SDL
├── docs/                # Relatório final, notas de design, prints
├── CMakeLists.txt / Makefile
└── README.md
```

> `arquivo.dat` e o vídeo de exemplo devem ser colocados em `original/` por quem
> tiver os arquivos do professor, mas **não devem ser commitados** (arquivos de
> vídeo sem compressão são enormes). Compartilhem via Drive/WeTransfer e cada um
> baixa localmente.

## Como compilar e rodar

### Pré-requisitos para o player (SDL2)

- **macOS (Homebrew):** `brew install sdl2`
- **Ubuntu / Debian / WSL2:** `sudo apt install build-essential libsdl2-dev`
- **Windows (MinGW):** baixe o pacote `SDL2-devel-*-mingw.tar.gz` nas releases oficiais da SDL2 e passe `SDL2_DIR` para o `mingw32-make` (copiando `SDL2.dll` para a pasta do executável).

### Compilação e execução

```bash
# build completo (gera ./recovery e ./player)
make

# ou compile individualmente:
make recovery
make player

# no Windows (MinGW):
mingw32-make SDL2_DIR=C:/caminho/para/SDL2/i686-w64-mingw32 player

# Entrega 1 — recria o arquivo .yuv a partir da árvore B+
# arquivo_raiz é opcional: por padrão usa "raizABM.dat" na mesma pasta do arquivo de dados
./recovery original/arquivo.dat saida.yuv [arquivo_raiz]

# Entrega 2 — player SDL2 lendo os frames diretamente da árvore B+ (3840x2160 @ 30 fps)
# Controles do player
# - Espaco: pausar/retomar; setas: navegar 1 frame; PageUp/Down: saltar 15 frames
# - +/-: alterar FPS; I: alternar reproducao normal/inversa; ESC/Q: sair
# - Mover o mouse ou pressionar uma tecla revela o OSD; ele some apos 3 s parado
# - Clique/arraste na barra para buscar (o player pausa durante o scrub)
# - O botao central alterna play/pause; no fim/inicio da reproducao ele vira Replay
# - O tempo exibido usa os 30 fps originais do arquivo, mesmo ao alterar a velocidade
./player original/arquivo.dat [arquivo_raiz]

# testes automatizados (recovery + btree_get_frame + cache + OSD)
make test
```

Coloque `arquivo.dat` **e** o arquivo de raiz da árvore (ex.: `raizABM.dat`)
dentro de `original/` — ambos são ignorados pelo git (ver `.gitignore`).

## Formato do vídeo

- Formato de pixel: `yuv420p`
- Resolução: 3840x2160 (4K UHD)
- Taxa de quadros original: 30 fps
- Tamanho de 1 frame: `3840*2160 + 2*(1920*1080) = 12.441.600` bytes (Y + U + V em 420p)


### Diagnostico: cliques no OSD

Com `SDL_RenderSetLogicalSize()` ativo, os eventos de mouse do SDL2 ja chegam
em coordenadas logicas. Recompile com a versao corrigida de `osd.c` e `osd.h`:

```bash
make clean
make
```

Para diagnosticar as coordenadas recebidas no clique, execute:

```bash
OSD_DEBUG=1 ./player original/arquivo.dat
```

O OSD aparece ao mover o mouse sobre a janela e fica visivel por cerca de
3 segundos apos a ultima atividade.
