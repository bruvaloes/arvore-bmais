# Entrega 2 — Validação da reprodução linear direta da árvore B+

## O que foi testado

Com `original/arquivo.dat` (7.582.662.384 bytes = 72.899 nós de 104.016 bytes) e
`original/raizABM.dat` (nó raiz `5306`) presentes localmente, compilamos e
executamos o player diretamente sobre a árvore B+, sem gerar nenhum arquivo
`.yuv` intermediário:

```bash
# Windows (MinGW + SDL2)
mingw32-make SDL2_DIR=C:/Users/slash/SDL2/i686-w64-mingw32 player
./player.exe original/arquivo.dat
```

## Resultados da reprodução completa

- **Frames reproduzidos:** 300 de 300 (índices `0..299`), encerrando
  limpamente ao atingir o fim da árvore (`exit=0`), sem travamento nem
  vazamento de recursos.
- **Integridade dos frames:**
  - Checagem automatizada comparando byte a byte blocos do início, meio e fim
    dos frames `0`, `150` e `299` retornados por `btree_get_frame()` contra
    buscas diretas via `bmais_buscar()` — **0 divergências**.
  - Testes unitários/integração (`make test`, `tests/test_btree_frame.c`)
    validados em Windows (MinGW) e Linux 64-bit (WSL Ubuntu), cobrindo leitura
    sequencial, acesso aleatório fora de ordem e índices/buffers inválidos.
- **Desempenho e taxa de quadros:**
  - Renderização SDL2 (`SDL_UpdateYUVTexture` + `SDL_RenderPresent` em textura
    `SDL_PIXELFORMAT_IYUV` 3840x2160): **~7,35 ms/frame** (folga ampla dentro
    do orçamento de 33,33 ms para 30 fps).
  - Leitura direta da árvore B+ (`btree_get_frame`):
    - Inicialmente (com `fsetpos` a cada folha e buffer de 256 KB): **102,04 ms/frame**
      (300 frames em 32,64 s; ~9,19 fps médios).
    - Após otimizar o percurso sequencial das folhas encadeadas em
      `bmais_ler_blocos` (evitando `fsetpos` quando `noAtual.proxima == pos_folha + 1`,
      com buffer de 1 MB): **49,86 ms/frame** no player completo (**17,52 s**
      totais; ~17,13 fps médios; **47,56 ms/frame** / ~531 MB/s sustentados sem SDL).
  - **Controle de taxa (30 fps):** o loop em `src/player/player.c` controla o
    ritmo via `SDL_GetPerformanceCounter` + `SDL_Delay` sobre o deadline de
    `33,33 ms/frame`, mantendo o teto exato de 30 fps sempre que o disco/cache
    fornece os dados acima de ~758 MB/s (pois cada frame 4K ocupa ~25,3 MB em
    páginas B+ com fator de ocupação ~50% em `arquivo.dat`). Em discos com
    banda abaixo de 758 MB/s na leitura fria, o gargalo é estritamente a taxa
    física de leitura de 7,58 GB — motivação direta para o cache em tabela de
    dispersão previsto na Entrega 3 (Issue #11).

## Portabilidade validada

Durante os testes em Windows, duas limitações da implementação original foram
identificadas e corrigidas em `src/btree/bmais.c` mantendo total compatibilidade
com macOS e Linux:

1. **Offsets 64-bit:** `arquivo.dat` tem ~7,06 GiB, ultrapassando o limite de
   2,14 GB de `long`/`fseek` no Windows; trocado para `int64_t` com
   `fsetpos`/`fgetpos` no Windows e `fseeko`/`ftello` (`_FILE_OFFSET_BITS 64`)
   em sistemas POSIX.
2. **Alocação de `Caminho` no heap:** a struct `Caminho` (`PILHA_MAX * sizeof(tNo)`
   ≈ 6,35 MB) causava stack overflow em inserções/remoções no Windows (stack
   padrão de 1–2 MB); movida para `malloc`/`free` em `bmais_inserir` e
   `bmais_remover`.
