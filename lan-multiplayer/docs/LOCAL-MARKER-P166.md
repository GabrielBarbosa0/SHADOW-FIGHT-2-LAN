# Marcador do jogador local — p166

## Escopo

O brilho amarelo deve acompanhar o lutador P1 na instância P1 e o lutador
P2 na instância P2, inclusive quando cruzarem de lado. Não altera controle,
identidade, IA, equipamentos, câmera ou autoridade de combate.

## Mapeamento ARM64 Definitive Edition

- `BJAHDOHJIKI.FDFHINHIFAJ`, RVA `0x3189694`: cria os dois sprites de
  ponteiro. Sprite primário em `+0x10`, secundário em `+0x18` (inativo inicialmente).
- `BJAHDOHJIKI.FPCGLHGCLJP`, RVA `0x318A060`: atualiza cenário/câmera e
  projeta os ponteiros. Não trocar seus argumentos: também afetam a câmera.
- `BJAHDOHJIKI.EEEJHDMDJBG`, RVA `0x318A730`: aplica pulsação/posição
  exclusivamente ao sprite recebido. Este é o ponto da correção.
- `+0x90`: modelo do cenário; largura em modelo `+0x40`.
- Escala em `+0x64`, deslocamento em `+0x7C`.
- Quarto argumento explícito de FPCGLHGCLJP: coordenada do segundo lutador,
  float em `+0x10`. A projeção original em `0x318A504..0x318A528` é
  `offset - (largura / 2 - coordenadaP2) * escala`.

Um contexto thread-local válido apenas durante FPCGLHGCLJP permite que o
hook de EEEJHDMDJBG substitua somente X do sprite primário, somente em luta
LAN e papel 2. Y, pulsação, câmera e posições dos lutadores ficam originais.
Não há cache persistente de objetos gerenciados. P1 e campanha passam intactos.

## Build e testes

APK separado: `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-166-local-marker.apk`.
SHA-256: `A23623F0410020399F7EDDC9196D062AD88ADDD2FD3AF19D2DD47136E3C00EDF`.
Assinaturas v2/v3 verificadas; instalado com `install -r` apenas nos MuMu
`127.0.0.1:5555` e `127.0.0.1:5557`. Originais e p165 preservados.

- 67 testes Python: OK.
- `tests/native/test_local_marker.c`: compilado para Android x86_64 e
  executado no MuMu 5555 com exit 0. Testa P1, P2, escala/deslocamento,
  cruzamento dos lutadores, campanha, sprite secundário, papel inválido e NaN.
- Validação visual em combate: pendente. Compilação e teste matemático não
  comprovam sozinhos que o efeito segue o lutador correto no jogo.

## Resultado da p166 e ajuste p167

A p166 sozinha NÃO resolveu: capturas `tmp/p166-fight-5555.png` e
`tmp/p166-fight-5557.png` mostram ouro à direita nas duas instâncias.
Logs confirmam papel 1 e projeção esquerda no primeiro, papel 2 e projeção
direita no segundo. O modo dual também mantém um sprite secundário ativo;
não confundir a execução do hook com aprovação visual.

`BJAHDOHJIKI.CLJDIGPEMMF` (`0x318AA80`) ativa o sprite secundário e troca
a textura do primário para `arrowSecondPlayer` em `0x318AB34`.
A p167 mantém a projeção anterior e, após o render LAN, copia o sprite do
secundário (ouro) para o primário, ativa o primário e desativa o secundário.
Não desativa o modo dual dos controles nem altera o flag de câmera `+0x84`.
Os ponteiros de sprite são relidos a cada render, sem cache persistente.

Métodos Unity confirmados no dump e nas chamadas nativas:

- `Component.get_gameObject`: `0x3B7C5F8`.
- `GameObject.SetActive`: `0x3B7F8E4`.
- `SpriteRenderer.get_sprite`: `0x3B8A048`.
- `SpriteRenderer.set_sprite`: `0x3B8A084`.

APK p167: `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-167-local-marker.apk`.
SHA-256: `8D29A4E23BA2F24AEE9B1E8F881D33B0F56E23CDA561FDC5E7AF43D59D8CB83D`.
Assinaturas v2/v3 verificadas; instalada nos dois MuMu sem limpar dados.

## Validação final da p167

Validação visual aprovada em combate LAN, após reiniciar o relay e confirmar
os dois ACKs do mesmo `MATCH_CONFIG` (`fingerprint=1a08e57de69398e3`):

- MuMu `127.0.0.1:5555`, papel P1: existe apenas um marcador dourado e ele
  aparece sob o lutador esquerdo (`tmp/p167-proof-top.png`).
- MuMu `127.0.0.1:5557`, papel P2: existe apenas um marcador dourado e ele
  aparece sob o lutador direito (`tmp/p167-proof-bottom.png`).
- Os dois lutadores continuaram visíveis, frente a frente, com Espada Ninja,
  e o combate permaneceu ativo nas duas instâncias.
- Não houve marcador dourado duplicado: o sprite secundário foi ocultado sem
  desligar o modo dual usado pelos controles e pela câmera.

Conclusão: a identidade visual local agora é diferente em cada peer, como no
jogo original: P1 marca o lutador esquerdo e P2 marca o lutador direito.
