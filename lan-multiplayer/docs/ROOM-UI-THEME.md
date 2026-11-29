# Tema visual da sala LAN

## Objetivo

O overlay da sala usa uma identidade inspirada nos menus em pergaminho do
Shadow Fight 2 sem copiar, nesta etapa, molduras ou texturas desgastadas do
jogo. A alteração é exclusivamente visual e não muda o transporte UDP nem o
fluxo de criar, entrar ou sair da sala.

O modal não possui um botão redundante para voltar ao jogo: tocar fora dele
fecha a interface e retorna ao jogo.

## Paleta catalogada

| Uso | Cor |
| --- | --- |
| Marrom escuro do pergaminho | `#6c4a35` |
| Fundo de pergaminho | `#bb9564` |
| Borda escura | `#34281c` |
| Título amarelo | `#f8f880` |
| Fundo marrom do título | `#673e24` |
| Botão de saída, escuro | `#8a4d2e` |
| Botão de saída, claro | `#bc804a` |
| Botão claro | `#ffffd9` |
| Botão claro, sombra | `#c6b69e` |
| Texto dos botões | `#2f251b` |

## Fonte

Durante a build, o script procura opcionalmente por
`assets/fonts/sakkal-majalla-bold.ttf` e a injeta somente na cópia modificada
do APK em `assets/sf2lan/fonts/`. O arquivo da fonte permanece ignorado pelo
Git porque sua licença de redistribuição não está documentada. Quando ele não
está disponível, o lobby usa `Typeface.DEFAULT_BOLD` sem impedir a build.

## Validação p173

- APK: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-173-clean-lobby.apk`
- SHA-256: `F71AAEE9C70DEE02C8C5CD5570894A4361F7F370B1D29A5A4C67C140AEA75702`
- assinatura APK v2 e v3 verificadas;
- fonte confirmada dentro do APK em
  `assets/sf2lan/fonts/sakkal-majalla-bold.ttf`;
- lobby aberto sem crash nos MuMu `127.0.0.1:5555` (1920×1080) e
  `127.0.0.1:5557` (1600×900);
- título, painel, campos, ações e botão flutuante LAN conferidos nas duas
  resoluções;
- ausência do botão de voltar confirmada e fechamento por toque externo
  validado nas duas instâncias.

O APK e o `users.xml` originais não foram alterados.
