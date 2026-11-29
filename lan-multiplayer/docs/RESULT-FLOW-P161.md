# Encerramento de partida LAN — investigação p161

Base: `44c9d5c` (p160). APK original e users.xml não editados.

## Problema reproduzido na p160

Depois do placar 2–0, as duas instâncias removem personagens/HUD e ficam
no cenário vazio. A confirmação de round não prova conclusão da partida.
Também falta sincronizar a passagem entre rounds (~5 s de diferença no teste).
O usuário pediu deixar a mensagem Perfect para depois e permitir repetir
partidas LAN sem o cooldown do duelo da campanha.

## Caminho nativo localizado (DE ARM64)

- `CPPLNBDPBGM.GDJANKNJPDE(bool)` — RVA `0x34E80B8`: finalização da
  partida. Se bool=true, chama `0x33C8BDC`; se esse gate retorna true,
  retorna antes do caminho normal que monta o resultado.
- `0x33C8BDC`: obtém `QuestsManager` por `0x349CA04`, preenche dados do
  combate e chama `ScheduleAndRunQuests(2)` em `0x349D544`. É uma passagem
  para scripts de campanha, não uma confirmação de que a tela foi aberta.
- `0x33BAAD4`: construção/despacho de resultado a partir de estatísticas,
  FightConfig e perfis. Um de seus caminhos chama `0x34F4B5C`.
- `CPPLNBDPBGM.JKDJHCCNADL(result)` — `0x34F4B5C`: encaminha resultado
  a `PreFight` (`Fight+0x198`).
- `PreFight.OpenEndFightScreen(result)` — `0x31E4A90`: abertura da tela.
- `Fight+0x100`: dados de término; `+0x19`: flag gravada na finalização.

## Candidata implementada

No experimento de autoridade de combate, somente para a instância de Fight
LAN ativa, chamar o finalizador com bool=false. Isso pula a passagem opcional
de missões, mas mantém construção de resultado e limpeza nativas. Fora do
LAN ou em build apenas de trace, preservar o argumento original.

Marcadores novos: `COMBAT_MATCH_FINISH`, `COMBAT_MATCH_FINISH_RETURN`,
`COMBAT_RESULT_READY`, `COMBAT_RESULT_OPEN`. Não presumir que a presença
de OPEN prova renderização; conferir tela e ação de voltar/jogar novamente.

Esta é uma hipótese em teste, não causa confirmada nem correção aprovada.
Não há alteração de cooldown nesta candidata. `ContentDuel` foi localizado,
mas getters de cooldown de `RaidViewContainer`/`RaidInfoSprite` pertencem
ao submundo e NÃO devem ser usados como atalho para o duelo LAN.

## Aceitação pendente

Terminar partida; mostrar vitória/derrota corretas; sair do cenário;
iniciar outra partida imediatamente sem reiniciar app nem editar save.
Manter controles, IA inativa e equipamentos. Não criar checkpoint de
conclusão enquanto esses pontos não estiverem comprovados nos dois MuMu.

## Teste p161 (28/11/2026)

APK SHA-256: `A379F0D4E9BF7A9F68C5A1FCBC79B4018274C44F63BA1678C684ECDBF6BE26C5`.
Instalado em `127.0.0.1:5555` e `127.0.0.1:5557`, sem limpar dados.
Os 67 testes Python passaram. A partida ficou empatando durante a pausa;
esses rounds não foram considerados prova de encerramento.

Após novos ataques normais e vitória por tempo, ambos chegaram ao final:

- P2: 22:09:49.626 MATCH_FINISH, .707 RESULT_READY/RESULT_OPEN, .713 RETURN.
- P1: 22:09:52.607 MATCH_FINISH, .701 RESULT_READY/RESULT_OPEN, .713 RETURN.
- Ambos continuaram com cenário vazio: `tmp/p161-end-5555.png` e
  `tmp/p161-end-5557.png`. Logs completos: `tmp/p161-live-5555.log` e
  `tmp/p161-live-5557.log` (artefatos locais ignorados pelo Git).

Conclusão: a hipótese de que apenas o gate de missões bloqueava a tela foi
rejeitada. O argumento original foi restaurado no código da candidata p162.
Não considerar p161 correção aprovada. Ainda há diferença de ~3 segundos
na finalização local, além da apresentação faltante.

## Candidata p162 — apresentação, não modo de simulação

Disassembly de `PreFight.OpenEndFightScreen`: em `0x31E4B08`, compara
`LIJACBBJKKH+0x20` com 17. Para 17 usa `PreFight+0x58` (prefab PvP),
instancia em `+0xA0` e chama `EndPvpFightScreen.Init` (`0x31AE52C`).
Outros modos usam prefab normal `+0x50`, instância `+0x98` e
`EndFightScreen.Init` (`0x33DE918`).

Somente no PreFight do Fight LAN ativo, selecionar modo de apresentação
11 (FightFriendly) no objeto de resultado. Preservar FightConfig no modo
17 e não alterar equipamentos, controles ou IA. Apresentar vitória (1) ou
derrota (0) conforme o placar `Profile+0x118` e o papel local, sem reexecutar
resolução de combate. Esses são valores de MCBMOHFBPGF, não do enum de
resultado de round. `LIJACBBJKKH.GMNGCJKLCDJ` (`0x30F2F70`) testa outcome=1.

Instrumentar prefab selecionado e instância criada para distinguir ausência
de UI de falta de chamada. Esta candidata ainda exige teste visual e saída.
Não restaurar FightConfig para duelo periódico 7: `0x33BB0B4..0x33BB1B0`
contém o ramo de processamento periódico, desnecessário ao LAN.

## Resultado p162 e candidata p163

A p162 confirmou `pvpPrefab=0x0`, enquanto o prefab normal existe. Em P1,
`COMBAT_RESULT_PRESENTATION role=1 wins=2/0 mode=11 outcome=1` foi seguido
de uma instância normal e da tela **You Win**, verificada visualmente.
P2 confirmou os dois KOs, mas permaneceu em stage=3, Loss_1, sem chamar
MATCH_FINISH. Portanto a apresentação resolveu somente um dos bloqueios.
Evidências: `tmp/p162-live-5555.log`, `tmp/p162-live-5557.log`,
`tmp/p162-end-5555.png` e `tmp/p162-result-5557.png`.

Na p163, autoridade de seleção/replay de ações, injeção remota de input e
reconciliação espacial só atuam durante stage=2/result=0. A chamada nativa
do finalizador de round também libera seleção de animações durante sua
execução, mesmo antes de o stage mudar. Isso evita suprimir Victory/Loss ou
sobrescrevê-las com Idle/ataques atrasados. Eventos recebidos fora do combate
são reconhecidos e descartados para não bloquear a fila. IA não é liberada.

Teste `tests/native/test_action_lifecycle.c`: sete condições de ciclo de vida;
compilado para Android x86_64 pelo NDK e executado no MuMu 5555: PASS.
Compilação host MSVC não disponível (assert.h ausente); não confundir essa
limitação de ambiente com o teste nativo executado. 67 testes Python: OK.

APK p163: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-163-end-choreography.apk`.
SHA-256: `8D7BE050515B9EE4D11DC4843CB08B327BD03F166B278DE609A25F4B9FB6F618`.
Instalado com `adb install -r` exclusivamente nos dois MuMu, sem limpar dados.
Teste visual de partida e revanche ainda em andamento; não é checkpoint aprovado.

## Validação p163 — vitória e derrota agora abrem (28/11/2026)

Partida real controlada por toques ADB, sem alterar HP ou save para forçar KO:

- Round 1: P2 COMMIT local 22:28:04.590; P1 COMMIT remoto .621 (31 ms).
  Ambos passaram para epoch=1 e retomaram o combate.
- Round 2: P2 COMMIT local 22:29:19.080; P1 COMMIT remoto .096 (16 ms).
- P1 RESULT_OPEN 22:29:20.163, wins=2/0, outcome=1, normalScreen não nulo.
- P2 RESULT_OPEN 22:29:20.379, wins=2/0, outcome=0, normalScreen não nulo.
- Verificação visual: **You Win** em P1, **You Lose** em P2, sem travamento.
  Diferença de abertura: 216 ms, não simultaneidade exata.
- OK dos dois resultados retornou ao mapa, sem reiniciar os processos.

Evidências locais: `tmp/p163-live-5555.log`, `tmp/p163-live-5557.log`,
`tmp/p163-result-5555.png`, `tmp/p163-result-5557.png`,
`tmp/p163-return-5555.png`, `tmp/p163-return-5557.png`.
Não usar `p163-end-*.png` como prova de resultado: são capturas anteriores
ao último KO, ainda durante o combate.

**Pendências explícitas:** o mapa mostra COMPLETED em ambos após OK;
selecionar outro evento e voltar ao duelo não libera o botão. Revanche
imediata ainda não funciona. Não há evidência suficiente para chamar isso
de cooldown de quatro horas: pode envolver estado de conclusão/configuração
em memória. `prepare_pvp_fight_config` modifica o objeto de configuração
original, não uma cópia; investigar seu uso após a luta antes de alterar
save, horários ou regras globais. `ContentDuel.Init` (0x3396A28) foi inspecionado,
mas nenhuma modificação adicional foi aplicada ali.

As estatísticas/recompensas do resultado ainda refletem a perspectiva nativa
antiga (inclusive Perfect e prêmio no perdedor); a correção atual escolhe o
resultado local e desbloqueia o encerramento, não corrige esses cálculos.
Não foi validada nesta rodada a vitória de P2 nem uma nova partida sem
reiniciar. Não criar checkpoint de conclusão integral desta etapa ainda.
Preservados APK-base, APK original, users.xml original e commits de rollback.
