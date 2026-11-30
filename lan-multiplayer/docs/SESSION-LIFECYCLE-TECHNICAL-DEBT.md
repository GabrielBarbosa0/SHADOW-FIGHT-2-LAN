# Dívida técnica: ciclo de vida da sessão LAN

Registro criado em 29/11/2026 a partir de comportamento observado em uma luta
LAN real. Atualização de 30/11/2026: pausa/retomada e saída voluntária com
desistência foram concluídas. Permanecem pendentes o retorno tardio de
equipamentos e o W.O. causado por encerramento abrupto ou perda de rede.

## 1. Equipamento do save reaparece após a saída do peer

### Comportamento observado

Quando um dos jogadores sai da sala ou da partida, o lutador que permanece pode
receber, depois de algum tempo, capacete, armadura e soco inglês. Esses itens
herdam efeitos do equipamento ativo no save:

- o sangramento de uma Kusarigama pode passar para o soco inglês;
- encantamentos de capacete e armadura voltam a produzir efeitos;
- o conjunto do Monge pode reativar as partículas e o poder do conjunto;
- magia e arma de longo alcance do perfil podem voltar a influenciar o Fighter.

### Hipótese a confirmar

O caminho canônico já intercepta `Profile`, `FightConfig`, `Fighter`, `Viewer` e
aplicação de itens. A regressão após a desconexão sugere um callback tardio, uma
reconstrução do Fighter ou um cache que volta a consultar o perfil/save original
depois de `DISCONNECT`/`resetSession()`. Isso ainda precisa ser comprovado por
logs; não assumir que seja apenas um erro visual.

### Contrato esperado

Do início da arena até o encerramento completo da partida, os dois Fighters
devem permanecer presos ao perfil canônico LAN: Shadow, equipamento básico,
Espada Ninja, sem encantamentos, magia, arma de longo alcance ou conjuntos. A
desconexão não pode executar fallback para o save. Caches e referências da luta
só devem ser liberados depois de um resultado terminal coordenado.

## 2. Pausa sincronizada

**Concluída na p190.** Consulte [`PAUSE-SYNC-P190.md`](PAUSE-SYNC-P190.md).

Contrato implementado:

- se P1 ou P2 pausar, ambos os jogos pausam a mesma luta;
- cronômetro, simulação, entradas e ações ficam congelados nos dois aparelhos;
- nenhum aparelho pode retomar sozinho;
- pausa e retomada usam geração/epoch e confirmação para tolerar duplicatas;
- colocar o aplicativo em segundo plano deve entrar no mesmo fluxo de pausa ou
  expirar para desistência, sem deixar o adversário lutando sozinho.

## 3. Saída durante a luta e vitória por W.O.

**Saída voluntária concluída na p193.** Consulte
[`FORFEIT-SYNC-P193.md`](FORFEIT-SYNC-P193.md). Encerramento abrupto, perda de
rede e processo morto ainda estão pendentes.

Sair da sala durante uma luta não deve apenas limpar a sessão local. A partida
precisa receber um único resultado terminal e terminar nos dois aparelhos.

Contrato implementado para saída voluntária:

- saída voluntária de P1: P1 perde por desistência e P2 vence por W.O.;
- saída voluntária de P2: P2 perde por desistência e P1 vence por W.O.;
- o resultado é idempotente e identificado por `match_epoch` e sequência;
- se o desistente ainda estiver conectado, ele recebe a tela de derrota;
- o jogador restante recebe a tela de vitória por W.O.;
- ambos saem da arena e voltam ao lobby em estado reutilizável;
- encerramento abrupto, perda de rede ou processo morto usa uma janela de graça
  curta antes de declarar W.O.;
- recompensas do modo LAN permanecem zeradas para evitar exploração;
- pacotes atrasados ou repetidos não podem aplicar dois resultados.

O pacote `DISCONNECT` existente pode continuar representando o encerramento de
transporte, mas o combate precisa de uma intenção terminal explícita antes da
limpeza local (por exemplo, `FORFEIT` + confirmação). Um `DISCONNECT` inesperado
durante `FIGHT_ACTIVE` deve convergir para o mesmo resultado após o timeout.

## Ordem de implementação

1. Instrumentar o caminho tardio de equipamento após a saída e identificar a
   primeira escrita que restaura itens/encantamentos do save.
2. Manter o perfil canônico fixo até o teardown coordenado e provar que a
   desconexão não restaura caches antigos.
3. Concluído: estado compartilhado de pausa com pedido, confirmação e geração.
4. Concluído para saída voluntária: terminal de desistência/W.O. antes do
   teardown local.
5. Concluído para saída voluntária: resultado idempotente e nova luta sem
   reiniciar o jogo ou o relay.
6. Pendente: detectar encerramento abrupto/perda de rede, aplicar janela de
   tolerância e convergir para o mesmo terminal de W.O.

Não misturar esta etapa com o laboratório visual, equipamentos selecionáveis,
matchmaking ou recompensas.

## Matriz mínima de aceitação

1. Usar um save com Kusarigama sangrenta e conjunto completo do Monge; P2 sai.
   P1 continua com Espada Ninja, sem soco inglês, partículas ou encantamentos,
   durante a espera e até o teardown.
2. Repetir invertendo P1 e P2.
3. Pausar por P1 e depois por P2: as duas telas congelam e retomam juntas, sem
   avanço de cronômetro ou ação durante a pausa.
4. P1 sai voluntariamente: P2 vence por W.O.; P1 perde por desistência; ambos
   retornam ao lobby.
5. Repetir a saída voluntária com P2.
6. Forçar encerramento do aplicativo e perda de rede em cada papel: o peer
   restante vence após o timeout definido, sem travar na arena.
7. Repetir e reordenar os pacotes terminais: nenhum resultado é aplicado duas
   vezes e nenhuma tela diverge.
8. Iniciar outra luta após cada cenário: sem itens, encantamentos, resultado ou
   estado de pausa herdados da luta anterior.

## Pontos já localizados para a investigação

- `LanTransport.java`: recepção de `DISCONNECT` atualmente chama
  `resetSession()` imediatamente;
- `protocol.py`: `PacketType.DISCONNECT = 6` e `InputMask.PAUSE = 1 << 5`;
- `sf2_lan_hook.c`: `inject_remote_input()` remove `BUTTON_PAUSE` e contém os
  hooks de `Profile`, `FightConfig`, `Fighter`, `Viewer` e equipamentos;
- `sf2_lan_combat_probe.h` e `sf2_combat_terminal.h`: base do terminal
  autoritativo que deve ser estendida para desistência, sem duplicar KO/round.
