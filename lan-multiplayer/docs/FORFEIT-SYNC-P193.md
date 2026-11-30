# Desistência e vitória por W.O. — p193

## Resultado

A p193 converte o botão de saída do menu de pausa em uma desistência
autoritativa durante uma luta LAN. O jogador que sai recebe derrota, o peer
recebe vitória, os dois abrem a tela final e todas as recompensas permanecem
zeradas. Fora de uma luta LAN, o callback original do jogo continua inalterado.

APK validado:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-193-forfeit.apk`
- SHA-256: `5C666DEAACAA5CFE2055985609B68F76E4994A2CBA853B59A6536E1F5109A84B`

## Protocolo e autoridade

- `LAN_COMBAT_FORFEIT` (`7`) é um resultado canônico exclusivo do protocolo.
- O jogo não possui um enum nativo de desistência; a aplicação local usa
  `PVP_TIMEOUT` (`6`) sem perder no pacote quem foi a autoridade e o perdedor.
- Somente o próprio jogador pode publicar sua desistência.
- O peer aceita `FORFEIT` apenas quando o proprietário do terminal é o papel
  oposto.
- Epoch e sequência já existentes no terminal de combate descartam repetição e
  impedem dupla aplicação.

## Pontos IL2CPP e estado usados

- `PauseScreen.OnExitClick`: RVA `0x34C6204`.
- `PauseScreen.OnPlayClick`: RVA `0x34C6364`, usado para retomar e fechar o
  overlay antes da finalização.
- `ApplicationController.Update`: RVA `0x32458E8`, ponto global da thread
  principal que consome a desistência pendente.
- `Fight + 0xD8`: resultado nativo da luta.
- `Fight + 0x190`: estágio do ciclo de combate; a desistência só é consumida no
  estágio ativo `2`.
- `Profile + 0x118`: vitórias do jogador. A desistência prepara `2/0` para que
  o finalizador encerre a partida, e não apenas o round.
- `Fight.player` e `Fight.opponent`, junto do `Profile` de cada `Fighter`,
  determinam vencedor e desistente sem depender do lado visual da tela.

O terminal executa primeiro o finalizador de round e depois o finalizador da
partida. O caminho de resultado LAN já existente remove recompensas, contadores
de campanha e persistência no save.

## Evidência de validação

Os testes foram feitos nas duas instâncias MuMu Android 12, conectadas ao mesmo
relay UDP `24190`:

1. P1 abriu o pause e escolheu sair.
2. P1 exibiu `You lose!`; P2 exibiu `You win!`.
3. P2 abriu o pause em uma segunda luta e escolheu sair.
4. P2 exibiu `You lose!`; P1 exibiu `You win!`.
5. Nas quatro telas, prêmio, bônus, estrelas e moedas foram `0`.
6. Os logs registraram exatamente um `COMBAT_TERMINAL_COMMIT result=7` em cada
   réplica, com `source=local` no desistente e `source=remote` no peer.
7. A segunda luta foi iniciada na mesma sessão, sem reiniciar APK ou relay.
8. Os 73 testes automatizados passaram antes do checkpoint.

## Limite deliberado

Esta etapa cobre o clique voluntário no botão de saída durante uma luta LAN.
Processo encerrado, aplicativo morto e perda de rede ainda precisam de timeout
e janela de tolerância antes de declarar W.O.; continuam registrados em
`SESSION-LIFECYCLE-TECHNICAL-DEBT.md`.
