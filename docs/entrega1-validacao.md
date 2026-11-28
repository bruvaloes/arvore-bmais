# Entrega 1 — Validação da recuperação

## O que foi testado

Com `original/arquivo.dat` e `original/raizABM.dat` (arquivos do professor,
não versionados) em mãos, rodei:

```bash
make
./recovery original/arquivo.dat original/saida.yuv
```

Saída do programa:

```
Blocos recuperados: 3645000 (chaves 0..3644999)
```

## Resultados

- **Tamanho do arquivo gerado:** 3.732.480.000 bytes.
- Isso bate exatamente com `3.645.000 blocos × 1024 bytes` e também com
  `300 frames × 12.441.600 bytes/frame` (300 frames em 3840x2160 yuv420p),
  ou seja, nenhuma chave ficou faltando nem sobrando no percurso sequencial
  a partir de `0`.
- **Checagem visual:** convertido o `.yuv` para PNG nos frames 0, 150 e 299
  com `ffmpeg -f rawvideo -pixel_format yuv420p -video_size 3840x2160`. As
  três imagens mostram uma cena de trânsito urbano nítida e coerente entre
  si (mesma rua, carros avançando entre os frames), confirmando que os
  blocos foram recuperados na ordem correta e sem corrupção.

## Observação

O arquivo de exemplo `Bund Nightscape.yuv` (fornecido junto com o material
do professor) **não é** o mesmo vídeo armazenado em `arquivo.dat` desta
árvore — apesar de ambos terem exatamente o mesmo tamanho (mesma resolução
e mesma quantidade de frames), o conteúdo dos pixels é diferente. A
validação de corretude foi feita, portanto, pela inspeção visual descrita
acima, e não por comparação byte a byte com esse arquivo de exemplo.
