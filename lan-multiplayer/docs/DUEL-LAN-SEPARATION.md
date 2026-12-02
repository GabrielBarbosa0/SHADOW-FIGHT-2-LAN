# Separação entre Duelo e lobby LAN

## Regra de produto

O modo Duelo do APK original deve continuar com suas regras, recompensas,
cooldown e gravações de save originais. O lobby LAN não deve clicar, desbloquear
ou alterar o Duelo para abrir uma partida multiplayer.

## Primeira etapa

- `CRIAR SALA` e `ENTRAR NA SALA` dividem a primeira linha do lobby.
- `INICIAR LUTA` e `SAIR DA SALA` dividem a segunda linha.
- O botão de início já ocupa sua posição definitiva, mas fica desabilitado
  enquanto não existir uma abertura nativa independente da arena.
- Nenhum cooldown, recompensa ou campo do `users.xml` é alterado.
- A build não deve fingir que criou uma arena nem redirecionar silenciosamente
  o usuário para o Duelo.

## Próxima etapa nativa

O anfitrião poderá solicitar o início somente depois que os dois jogadores e a
configuração da partida estiverem confirmados. O pedido deverá ser reconhecido
pelo segundo jogador e consumido na thread principal do Unity. Só nesse ponto a
sessão LAN será armada e uma FightScene transitória poderá ser criada.

Os pontos já identificados para essa investigação são:

- `MapScene.Update`: RVA `0x35212C0`, candidato para consumir o pedido na
  thread Unity;
- `InfoBattle.GetCurrentFight`: RVA `0x34FF8B4`;
- `InfoBattle.OnFightButtonClick`: RVA `0x3501690`, útil para entender o fluxo,
  mas não deve ser chamado como atalho porque mantém as regras do Duelo;
- `FightScene.CreateFight`: RVA `0x3234A0C`, já instrumentado após a criação da
  cena.

Até essa abertura independente existir, preservar o commit `f275a7d` como
rollback funcional da interface e do multiplayer acionado pelo fluxo
experimental anterior.

## Validação da interface p174

- APK: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-174-duel-lan-separation.apk`;
- SHA-256: `13329AFF585268644D78A2C56E0FFF55956E8520444F66358EE6DC1356B8EED2`;
- assinatura APK v2 e v3 verificada;
- instalação incremental concluída nos dois MuMu, sem limpar dados;
- duas linhas com larguras iguais validadas em 1920×1080 e 1600×900;
- nenhuma legenda cortada;
- `INICIAR LUTA` confirmado como desabilitado enquanto o backend independente
  ainda não existe;
- APK e `users.xml` originais preservados.

## Investigação da arena independente (p175–p179)

Esta investigação avançou o fluxo, mas **ainda não constitui um checkpoint
jogável**. Não substituir o rollback p174 por nenhuma destas candidatas.

### O que foi comprovado

- O protocolo ganhou `ARENA_OPEN` (23) e `ARENA_OPEN_ACK` (24), com reenvio e
  confirmação antes de abrir a cena. O relay Python também reconhece e
  encaminha esses pacotes.
- Apenas P1 habilita `INICIAR LUTA`; P2 recebe o mesmo pedido confirmado.
- O pedido é consumido na thread Unity por `DojoScene.FixedUpdate`, RVA
  `0x3108844`. Entrar na sala, sozinho, não arma os hooks da luta.
- `HONJLEOFCHE.KLMECFCBPKM`, RVA `0x32936E4`, fornece o gerenciador de
  configurações. A lista em `HONJLEOFCHE+0xB0` contém a configuração canônica
  identificada por `mountain`, `samurai_spirit` e `RANDOM_EQUIPMENT`.
- O nome opcional em `FightConfig+0x30` está vazio e não pode ser passado para
  `HONJLEOFCHE.CHMHCGFNLKL` (`0x32AD7D8`) como chave de clone.
- `il2cpp_object_get_size` (`0x1A6E89C`) reportou 400 bytes para o objeto. Uma
  cópia gerenciada nova foi criada sem alterar a definição original.
- `KIDNDKJAKKL.GOEDKFHNJHK` (`0x35255B4`) aceitou a cópia nos dois MuMu e
  carregou `ModuleFight`. As duas telas chegaram a `Shadow vs Shadow`.

### Bloqueio encontrado

A abertura direta de `ModuleFight` pula o preparador de contexto usado pelo
jogo. A cena lança `NullReferenceException` em
`Nekki.SF2.Core.Fights.Controls.ActionButtons.Init` e `Stick.Start`, ao tentar
resolver `EILGJGLAIIE`, antes de `FightScene.CreateFight`. Por isso a tela VS
fica parada e a arena ainda não é jogável.

O preparador interno `NJBJOBKIPLM.HCHGCPBGNDD` (`0x33BC8A4`) recebe um
descritor de luta, registra esse descritor nos campos estáticos e só depois
abre `ModuleFight`. O campo estático observado em `+0x2C8` está nulo quando o
lobby é aberto diretamente no dojo; portanto não existe descritor atual que
possa ser clonado nesse ponto. A p179 confirmou isso e voltou ao caminho
direto apenas para diagnóstico.

### Hipótese anterior (substituída pela auditoria abaixo)

Localizar a fábrica/lista que cria o descritor `ABEJDADOLIF` associado ao
`FightConfig`, ou criar uma instância transitória válida com os mesmos campos
que o preparador interno espera. Depois, chamar o preparador com cópias do
descritor e do `FightConfig`, `progression=false`, sem passar por
`InfoBattle.OnFightButtonClick`. Validar que `ActionButtons`, `Stick` e
`FightScene.CreateFight` inicializam antes de considerar a separação concluída.

Evidência resumida: `docs/evidence/p178-independent-arena.txt`.

## Auditoria de tipos e efeitos colaterais — 2026-11-29

**Correção importante das hipóteses acima:** não procurar um segundo descritor
para colocar a definição de luta em `+0x40`. O dump local
`build/il2cpp-dump-p175/dump.cs` e a desmontagem ARM64 mostram:

| Objeto / método | Evidência |
| --- | --- |
| `GKNKCLFAOGJ` | É a definição de luta de 400 bytes encontrada na lista; contém mapa em `+0x38` e regras em `+0x150`. |
| `GKNKCLFAOGJ+0x10` | Identificador `ABEJDADOLIF`, não outra definição de luta. |
| `GKNKCLFAOGJ+0x40` | Nó de mapa `DKEEDGOIEEO`; substituir por `GKNKCLFAOGJ` viola o layout esperado. |
| `InfoBattle.GetCurrentFight`, `0x34FF8B4` | Retorna `GKNKCLFAOGJ`. |
| `NJBJOBKIPLM.HCHGCPBGNDD`, `0x33BC8A4` | Primeiro argumento é diretamente `GKNKCLFAOGJ`; terceiro é `DKEEDGOIEEO`. |
| chamada em `0x33BCB8C` | Invoca `MINELLGJEEE(ABEJDADOLIF)`, `0x307646C`, que escreve no objeto de jogador em `+0x270` e chama `0x30130C0`. Não é um lançamento livre de efeitos de campanha. |
| callback `0x33D08C4` | Também percorre estado do jogador e chama `0x33C6374`, `0x33D1098`, `0x2FAEE5C`; isolar esses efeitos antes de reutilizar o preparador. |
| `ActionButtons.Init`, `0x3192AB4` | Em `0x319301C`, resolve configuração pelo método genérico `0x1E4B248` e lê `ShowController` em `+0x21`, pertencente a `BuildSettingsConfig`. |

O último booleano do preparador **não foi identificado como uma opção para
desligar progressão**. A indicação anterior `progression=false` era uma
inferência incorreta. Tampouco está comprovado que a exceção de DI seja causada
pela ausência do objeto no campo estático `+0x2C8`: a resolução de
`BuildSettingsConfig` deve ser investigada separadamente.

### Alterações desta retomada

- Removida a função que clonava um objeto estático e sobrescrevia seu `+0x40`
  com uma definição de luta de tipo incompatível.
- A seleção da configuração agora verifica a classe `GKNKCLFAOGJ` em runtime.
- O início continua abortando antes da transição, com sessão desarmada e log
  explícito. Não chamar o preparador de campanha só porque o tipo foi corrigido.
- A cópia atual é **rasa**: listas, nó de mapa e identificador permanecem
  compartilhados. Ela não comprova isolamento de save e não deve ser usada
  para uma luta independente até que os objetos mutáveis estejam isolados.
- O repack com `-RebuildBridge` inclui a fonte em
  `assets/sf2lan/fonts/sakkal-majalla-bold.ttf`, inclusive usando bases antigas.
- Adicionado `scripts/audit-arena-types.py`: valida sete premissas de tipos/RVAs
  contra o dump local, sem distribuir o dump nem alterar o APK.

### Validação e pendências

Compilação ARM64 passou, 67 testes Python passaram, auditoria de tipos passou
e o parser PowerShell aceitou o repack. Não foi gerado nem instalado novo APK
nesta retomada; nenhum save do dispositivo foi modificado por estas ações.
Os testes não comprovam abertura de arena nem isolamento do duelo.

Próximo trabalho: localizar o registro/carregamento de `BuildSettingsConfig`
no fluxo original e montar apenas o contexto de cena necessário. Separar
explicitamente os efeitos persistentes do preparador e da finalização; depois
validar lobby → arena → resultado → nova luta nos dois MuMu e comparar os
campos de progresso, recompensa e cooldown do duelo. Manter p174 como rollback
instalável e não declarar esta etapa como checkpoint jogável.

## Retomada: preparação da arena p180/p181 — 2026-11-29

Este registro sucede o estado da auditoria acima. A p180 foi gerada e instalada
nos dois MuMu (5555 e 5557), com backup prévio em `backups/p180-before-p1`
e `backups/p180-before-p2`. O APK original e o save de distribuição foram
preservados. O teste usa relay no PC; não comprova conexão direta entre celulares.

- O botão enviou o pedido à thread Unity; ambos os aparelhos abortaram antes
  da transição, com `Arena LAN: falha ao preparar contexto temporario`.
- Encontrado erro na resolução de `BuildSettingsConfig`: seu namespace é
  `Core.Configs.Models`, mas a busca anterior usava namespace vazio. A p181
  corrige isso e inclui diagnóstico por lista/configuração.
- Os containers `List<T>` da configuração são clonados, com arrays separados
  e barreiras de escrita. Seus elementos ainda são compartilhados até a
  clonagem específica dos perfis; isso NÃO comprova isolamento completo.
- O contexto temporário dos controles fica restrito a `ActionButtons.Init`
  (`0x3192AB4`) e `Stick.Start` (`0x3572818`), com MethodInfo específico
  `0x41D8DB8`. Não substitui globalmente a configuração do jogo.
- Adicionado estado nativo de abertura (fila, carregamento, luta, falha)
  para o lobby fechar em ambos os lados e permitir nova tentativa após falha.

Validação estática: 67 testes Python e oito premissas do dump passaram.
A p180 não abriu a arena; a p181 permanece candidata, sem checkpoint aprovado.
Ainda é necessário provar abertura, controles, fim de luta, retorno e repetição,
além de comparar progresso/recompensas/cooldown antes e depois.

### Resultado observado da p181

Instalada nos dois MuMu. SHA-256:
`AD4EB474AE8715EB9E443569B8DD6FFF9864F5631B59819D73561E85EEB81331`.
Em ambos, `accepted=1` e duas resoluções de controles confirmam a superação
do bloqueio anterior. Porém o carregador falhou em `CBGFNOBBKEM` (`0x33C1524`),
chamado por `JPBDCHPCDIM` (`0x33C289C`), com índice de lista fora de faixa.
A mudança para PVP estava ocorrendo antes da criação dos perfis. A candidata
p182 preserva o modo de seleção do template durante o carregamento; a conversão
para PVP continua no ponto existente `prepare_pvp_fight_config`, antes de criar
o combate. A p181 NÃO é checkpoint jogável. Evidência visual local:
`tmp/p181-loader.png`.

### p182: abertura independente confirmada (teste em andamento)

SHA-256: `652FE4E081782B3777143D53E9145A217E64A3511F02DC926B0B5FBFBC134B51`.
Instalada nos dois MuMu. Pelo dojo: abrir LAN, conectar ambos ao relay e clicar
INICIAR LUTA em P1 abriu a arena nas duas telas, sem navegar para o Duelo.
Capturas `tmp/p182-arena-p1.png` e `tmp/p182-arena-p2.png` mostram cronômetro
136, Shadow/Espada Ninja e marca local correta. Logs de P1 às 12:47:39–40
registram `KatanaStepForward` e `KatanaSlash` publicados por P1 e aplicados
do jogador 2 após comando no segundo MuMu. A IA continua suprimida.
Ainda falta validar o ciclo completo e isolamento persistente; não marcar
como separação concluída apenas pela abertura bem-sucedida.

### p182: ciclo final e vazamento de campanha confirmado

Dois rounds por timeout encerraram 2–0. Em 12:52:14 os dois processos
registraram `COMBAT_RESULT_PRESENTATION`: P1 outcome=1 e P2 outcome=0.
Capturas `tmp/p182-result-p1.png` / `p182-result-p2.png` mostram You win/You lose.
Ao confirmar OK, o jogo voltou ao MAPA, não ao dojo. A desativação anterior
só no dojo deixou os hooks LAN ativos nos previews do mapa.

O comparador semântico `scripts/compare-lan-save.py` identificou sete diferenças
por aparelho entre o backup inicial e o save pós-luta: contador de aberturas,
Money +624, Bonus +9, FirstHits +1, LongRounds +2, PerfectRound +2,
TournamentsBeaten +1. Os registros de Duelo/cooldown não mudaram. Logo,
**modo 17 sozinho NÃO isola recompensas nem contadores de campanha**.

### Candidata p183 (exige novo teste)

- `MapScene.CEPBMJEECNN`, `0x352314C`: desarma LAN antes dos previews de mapa.
- `MapScene.Update`, `0x35212C0`: consome o mesmo pedido de abertura do dojo.
- `CPPLNBDPBGM.GDJANKNJPDE`, `0x34E80B8`: na arena independente, desliga o
  gate de quests e delimita a chamada de finalização nesta thread.
- Chamada `0x34E833C` → `NJBJOBKIPLM.GDJANKNJPDE`, `0x33BAAD4`: substituída
  somente nessa janela e para a configuração ativa por um resultado temporário
  `LIJACBBJKKH` (0x80 bytes), usando seu construtor `0x30F2F90`. Não executa
  o pipeline de recompensas/counters. A limpeza nativa do combate permanece.
- `0x34F4B5C` continua entregando o resultado à tela normal e à correção de
  perspectiva Win/Lose já existente. As recompensas temporárias ficam em zero.

Não restaurar saves antigos sobre os atuais. Comparar a p183 contra o snapshot
pós-p182, para não confundir os ganhos já observados com efeitos da candidata.

### p183: teste real em 29/11/2026, 13:17–13:24 (ainda parcial)

APK SHA-256: `39EDDE7EB95AE7810F44BF5219836CB7324A79185A08AEC7052F4F945566D61D`.
Instalada somente em MuMu `127.0.0.1:5555` e `127.0.0.1:5557`.
INICIAR LUTA no dojo abriu ambas as arenas. Comandos pelos dois analógicos
e ataque de P1 foram exercitados. Dois rounds por timeout terminaram 2–0.
Às 13:22:57, ambos registraram o bypass de settlement; apresentação de resultado
P1 outcome=1 / P2 outcome=0. Capturas `tmp/p183-result-p1.png` e
`tmp/p183-result-p2.png`: You win/You lose, moedas e experiência em zero.
Não confundir os contadores visuais Perfect com uma validação das mensagens
de combate, que continuam fora desta etapa.

OK retornou ao mapa nos dois aparelhos, desarmando LAN às 13:23:26.
`tmp/p183-map-lobby.png` mostra INICIAR LUTA habilitado e Duelo original
ainda disponível. Não foi necessário clicar no Duelo para entrar na LAN.

**Isolamento persistente incompleto:** comparação de `tmp/p182-after-pN-users.xml`
com `tmp/p183-after-pN-users.xml` (N=1,2), depois de OK:

- Money/Bonus, registros de Duelo e cooldown: sem alteração;
- GameLaunchIndex: +1 (abertura do aplicativo);
- LongRounds: +2; PerfectRound: +2; TournamentsBeaten: +1 em ambos.

Portanto, o bypass de settlement corrigiu recompensas, mas não todos os
contadores. Ainda localizar os escritores desses três contadores; não restaurar
o save antigo nem zerar contadores para ocultar o problema.

**Segunda partida:** clique no LAN do mapa abriu a cena em ambos (`accepted=1`
às 13:23:53), mas o START ficou bloqueado. O relay descartava as novas
FightConfigs no primeiro FIGHT_READY após o ciclo anterior; os clientes já
tinham confirmado as configs entre si e não as reenviavam. Correção no relay:
ARENA_OPEN novo e válido de P1 reinicia o ciclo ANTES das configs; retransmissão
do mesmo pedido não apaga estado. Teste de regressão adicionado (68 testes
Python passam). A correção do relay ainda exige repetir duas partidas reais.

O relay foi reiniciado com o código corrigido e os dois aplicativos reabertos
para sair da segunda arena bloqueada. Nenhum save foi restaurado. Não há novo
checkpoint aprovado. Próximos gates: segunda partida completa, isolamento dos
contadores, teste do Duelo original fora da LAN e conexão direta sem relay.

### Dívida técnica descoberta na p200: travamento entre rounds

Diagnóstico posterior em 30/11/2026 confirmou que o travamento observado nas
candidatas de isolamento de conquistas p201–p206 já existia na p200. Portanto,
esse comportamento não pode ser atribuído às tentativas de bloquear os
contadores; elas apenas herdaram o defeito da APK-base.

Na troca de round, o relógio remoto reinicia em zero enquanto o relógio local
pode conservar o valor do round anterior. O frame pacing interpreta essa
regressão normal como grande avanço local e bloqueia o `FixedUpdate` até o
relógio remoto alcançar novamente o valor antigo. Nesse período um aparelho
fica imóvel, o outro continua simulando e, depois de vários segundos, a luta
aparenta voltar ao normal sozinha. O ensaio registrou o local parado em `1453`
enquanto o remoto avançava de `0` até `1444`, sem timeout, desconexão, ANR ou
erro de socket.

A p200 também contém incompatibilidade entre bridge Java e biblioteca nativa:
o Java consulta `nativeReadCombat()` continuamente, mas o símbolo não existe em
`libsf2lanhook.so`. Foram observados 2.267 `UnsatisfiedLinkError` em cerca de
dois minutos. Esse spam é um problema adicional de empacotamento/desempenho,
mas não explica sozinho o bloqueio determinístico do round.

Correção futura: detectar mudança/regressão do relógio ou epoch de round e
reiniciar a referência do pacing antes de comparar os frames. Depois, gerar a
APK com bridge e biblioteca nativa reconstruídas juntas. Revalidar primeiro a
troca de dois rounds; somente então retomar o isolamento das conquistas.

### Experimentos p204–p206: escritores de contadores (reprovados/inconclusivos)

Essas candidatas foram construídas apenas para localizar o caminho que persiste
os contadores de campanha. Nenhuma delas substitui o checkpoint estável
`5c6f138da5053f201a194d19abb227356740fbbf`.

- **p204** interceptou `PGOCKBNOCOL.OKFHLJJAJOO(string)`, RVA `0x33170D8`.
  A auditoria real reprovou a hipótese: P1 ainda alterou `Combo10`, `Combo3`,
  `Combo6`, `FirstHits`, `LongRounds`, `PerfectRound` e `TournamentsBeaten`.
  O hook não registrou execução durante a liquidação do round.
- **p205** interceptou `XmlElement.SetAttribute(string,string)`, RVA
  `0x38C0D28`. A auditoria válida também reprovou a hipótese: P2 ainda alterou
  `Combo3`, `Combo6`, `FirstHits`, `Losses` e `PerfectRound`. O jogo modifica o
  `XmlAttribute` existente em vez de chamar esse overload.
- **p206** passou a interceptar `XmlAttribute.set_Value(string)`, RVA
  `0x38B715C`, filtrando somente o atributo `CurrentValue` durante a arena LAN.
  A engenharia reversa sustenta esse caminho: o escritor obtém o atributo pela
  coleção e chama virtualmente o setter. Entretanto, a candidata **não foi
  validada**: a primeira comparação com zero diferenças foi feita antes do fim
  do round e, na repetição, os clientes divergiram no cronômetro e acabaram
  travando antes da liquidação. Não houve log que provasse a execução do hook.

A automação usada inicialmente também era inadequada: repetia ataque a cada
`220 ms`, agravando a dessincronização e impedindo intervenção manual. Qualquer
novo ensaio deve usar no máximo três golpes espaçados por `1,5 s`, seguidos por
pausa de `4 s`, e parar assim que um round terminar.

Conclusão em 30/11/2026: preservar estes experimentos apenas como evidência de
investigação. Retomar desenvolvimento e testes no checkpoint `5c6f138`, que
mantém o combate funcional, aceitando temporariamente que os contadores de
conquistas ainda não estão isolados.

### Retomada p207: isolamento p206 com correção da troca de round

Decisão em 01/12/2026: retomar a candidata p206, mantendo o hook restrito ao
`CurrentValue`, e corrigir nela o travamento herdado do pacing. O relógio da
luta volta a zero entre rounds; comparar esse valor novo com o fim do round
anterior fazia um cliente aguardar centenas de frames. A p207 rastreia uma
geração independente para o relógio local e remoto. Enquanto apenas um lado
reiniciou, o pacing não bloqueia a simulação; ele volta a limitar a diferença
quando as duas gerações coincidem.

A mesma build passa a exportar stubs JNI neutros de `nativeReadCombat` e
`nativeReceiveCombat` quando a autoridade experimental de HP está desativada.
Isso elimina o spam de `UnsatisfiedLinkError` sem ativar o experimento. A APK
foi compilada e assinada com Java e nativo da mesma árvore. Ainda faltam os
dois gates em dispositivos reais: concluir uma troca de round sem congelar e
comparar o save depois da liquidação para validar definitivamente o p206.

### p208: autoridade de combate reativada sobre o isolamento validado

O teste da p207 confirmou que o hook de `CurrentValue` impediu alterações em
`PerfectRound`, `LongRounds` e `TournamentsBeaten`, mas também mostrou por que
o pacing sozinho não pode alinhar duas simulações que escolhem resultados
locais diferentes. Um cliente encerrou o round, enquanto o outro continuou
lutando; quando os dois relógios passaram a ter a mesma geração nominal, eles
ainda representavam rounds diferentes.

A p208 preserva integralmente a p207 e recompila somente a biblioteca nativa
com `SF2LAN_EXPERIMENT_HEALTH_AUTHORITY`. Esse caminho já havia sido validado
nas p155/p158: cada jogador publica o HP que possui, P1 decide timeout, eventos
terminais são aplicados uma única vez no peer e o epoch muda no reinício do
round. Permanecem ativos o pacing por geração e o isolamento de save da p206.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-208-authoritative-combat-save-isolation.apk`
- SHA-256: `937DF3E30BEFCE08945B22B71F74CCC8EBE6D06DA3F14F1BB09D49FB75E7378A`

Antes da entrega passaram 90 testes Python e os testes nativos ARM64 de
pacing, epoch e terminal. A biblioteca empacotada contém os marcadores de
aplicação/supressão de HP, terminal canônico, avanço de epoch, pacing e
isolamento de `CurrentValue`. O próximo gate é exclusivamente manual: dano nas
duas direções, fim de round por timeout ou KO, reinício simultâneo e auditoria
do save depois da liquidação.

### Validação manual da p208 e limites restantes

Teste manual em 01/12/2026 nas duas instâncias MuMu confirmou uma melhora
substancial em relação às p206/p207. A luta foi concluída sem o congelamento e
sem a divergência terminal observados anteriormente. O host registrou
`COMBAT_TERMINAL_COMMIT` às `11:43:01.922`; o peer suprimiu o resultado local,
aplicou o resultado do host e registrou o commit remoto às `11:43:01.975`, uma
diferença aproximada de 53 ms. Os snapshots finais também apresentaram HP e
cronômetro idênticos, com `maxLifeDelta=0` e `timerFramesDelta=0`.

O teste revelou duas pendências independentes da autoridade de HP/terminal:

1. Após um golpe exibido visualmente como `CRITICAL`, o personagem arremessado
   terminou em distâncias diferentes nas duas telas. Os snapshots preservados
   confirmam que a posição ainda diverge: para o mesmo P1 foram observados
   aproximadamente `x=867.85` e `x=1067.85`; para P2, `x=1679.24` e
   `x=1400.59`. Encostar o personagem na parede e executar um salto corrigiu a
   apresentação naquele teste, mas isso é apenas uma ressincronização casual.
   A p208 transmite posição somente como telemetria; impulso, velocidade,
   reação crítica e posição ainda não possuem uma fonte autoritativa. O log
   atual não possui marcador específico para `CRITICAL`, portanto a associação
   do início da divergência com esse efeito vem da observação visual do teste.
2. No começo da luta, um efeito de encantamento apareceu em somente uma tela.
   O status mostra que o perfil bruto de P1 ainda continha
   `RANGED_SILVER_SHURIKENS` e `Sphere2`, enquanto os perfis canônicos da luta
   já estavam normalizados para `NoRanged` e `NoMagic` nos dois aparelhos.
   Isso indica, como hipótese a validar, que algum efeito pode ser inicializado
   a partir do save local antes da aplicação completa do loadout canônico, ou
   pode sobreviver como estado visual residual. A correção deve limpar efeitos
   e encantamentos ao criar/reutilizar os fighters, não apenas substituir os
   identificadores de equipamento.

Os logs integrais e os snapshots usados nesta análise foram preservados em
`build/p208-runtime-validation/`. Esse diretório é evidência local de teste e
não faz parte do commit. A p208 passa a ser o checkpoint funcional para os
próximos experimentos; sincronização de física/posição e limpeza de efeitos de
encantamento permanecem explicitamente fora deste marco.

### Candidata p209: reconciliação espacial e perfis visuais sem perks

A p209 parte integralmente da APK p208 e mantém autoridade de HP/resultado,
pacing por geração e isolamento do save. Para atacar a divergência observada
depois de um `CRITICAL`, ela reativa o caminho experimental validado
parcialmente na p151: depois do `FightScene.FixedUpdate`, somente o modelo
físico do lutador remoto é transladado até o deslocamento publicado pelo dono
desse lutador. A aplicação continua dividida por papel (P1 publica o lutador
esquerdo; P2 publica o direito), preserva a calibração da geração e rejeita
pacotes velhos ou deltas não finitos/excessivos. `SF2LAN_TRACE_SPATIAL` ficou
ativo para o teste manual conseguir correlacionar posições local, recebida e
alvo.

O efeito unilateral de encantamento foi tratado antes da criação do Fighter.
`PreFight.ViewerInit` agora recebe duas cópias transitórias independentes do
perfil canônico, com as listas de perks de arma, armadura e elmo vazias. Os
perfis persistentes recebidos do save não são limpos nem modificados por essa
etapa. `CreateVS`, a fábrica de `RANDOM_EQUIPMENT` e os demais bloqueios de
equipamento permanecem como proteção posterior.

APK gerada e assinada, deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-209-authoritative-spatial-enchantment-cleanup.apk`
- SHA-256: `17E0C08550405FFB536A74B11222F2C1A8F1C74E583AB010887E00294F1FDE35`
- SHA-256 de `libsf2lanhook.so` empacotada:
  `BFE636D99F16432A0F7668C7753298231A68F85A36A94AF5DCF0F9EB0B539B5E`

Passaram 93 testes Python, a compilação ARM64 com autoridade de HP e tradução
do modelo, a inspeção dos marcadores nativos e a verificação das assinaturas
APK v2/v3. O gate manual deve repetir um arremesso crítico, observar possível
jitter/teleporte, confirmar colisões dos dois lados e verificar que nenhum
efeito de encantamento aparece no início. Esta candidata ainda não substitui o
checkpoint p208 até esses pontos serem validados em dois aparelhos.

### Candidata p210: vida autoritativa refletida na HUD isolada

O teste manual da p209 confirmou que dano, fim de round e fim de luta
continuavam funcionando, mas as duas barras de vida permaneciam visualmente
cheias. A causa não estava na autoridade de combate: os logs mostraram HP real
decrescendo até zero e terminais sendo consumidos. A regressão era de
apresentação. Para impedir o efeito unilateral de encantamento, `ViewerInit`
passou a receber clones transitórios sem perks; `PlayerLifeBar` lia a vida
desses clones, enquanto os golpes alteravam os perfis independentes dos
`Fighter`.

A p210 conserva os clones visuais e o isolamento do save. Depois de cada
aplicação autoritativa, ela copia somente o HP normalizado dos dois Fighters
para os respectivos perfis transitórios usados pela HUD. A sincronização roda
tanto antes de uma eventual retenção de pacing/pausa quanto depois da
simulação, para cobrir dano remoto recebido e dano local calculado no frame.
Equipamentos, perks, resultado e perfis persistentes não são modificados por
esse caminho.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-210-authoritative-hud-health.apk`
- SHA-256: `DC427958B2A7F65A5021466B31CCE60686E4BEF6149A9AE64F1CF4FD0A283215`

Passaram 94 testes Python e a compilação ARM64 com autoridade de HP,
reconciliação espacial e rastreamento espacial. A assinatura foi validada nos
esquemas APK v2/v3. O gate manual é confirmar que as duas barras diminuem em
ambos os aparelhos sem reaparecimento de efeitos de encantamento e que KO,
troca de round e fim da luta continuam sincronizados.

### Validação manual da p210 e pendências observadas

O teste manual em 01/12/2026 nas duas instâncias MuMu confirmou que as barras
de vida voltaram a diminuir e que a luta continuou avançando. Portanto, o
espelhamento de HP dos Fighters para os perfis transitórios da HUD corrigiu a
regressão visual introduzida na p209.

O teste também confirmou duas pendências que impedem considerar completo o
isolamento do modo LAN:

1. A segunda instância recebeu a conquista `CUIDADOSO`. O bloqueio atual de
   `CurrentValue` cobre os contadores de campanha já auditados, mas ainda não
   intercepta todo o caminho responsável por conceder conquistas.
2. O efeito de Frenesi apareceu nas duas telas. Isso indica que a limpeza das
   listas de perks no `ViewerInit` não elimina todas as fontes de efeitos
   ativos; o efeito pode ser materializado ou reutilizado depois da criação
   dos perfis visuais.

Essas ocorrências ficam documentadas como dívidas técnicas. A p210 é aceita
como checkpoint funcional para sincronização de vida e estabilidade da luta,
mas não como conclusão do isolamento de conquistas e encantamentos.

### Candidata p214: restauração de vida/posição e remoção do controle de incursão

O teste manual da p213 confirmou que os equipamentos aleatórios passaram a
aparecer nos jogadores e lados corretos. A mesma candidata, porém, voltou a
mostrar a vida cheia, apresentou divergência de movimento/posição depois da
troca de round e exibiu o botão de carga de incursão acima do analógico.

Os logs da luta mostraram que a p213 detectava a troca de round em instantes
diferentes nos dois processos. A inspeção da biblioteca empacotada confirmou
que a recompilação anterior não havia conservado os caminhos condicionais de
autoridade de HP e tradução do modelo que estavam ativos e validados na p210.
A p214 recompila a mesma base p213 com
`SF2LAN_EXPERIMENT_HEALTH_AUTHORITY`,
`SF2LAN_EXPERIMENT_MODEL_TRANSLATION` e `SF2LAN_TRACE_SPATIAL`.

O controle adicional foi identificado no dump como
`ActionButtons._btnRaidCharge`. `ActionButtons.Init` herda o estado de incursão
do perfil persistente mesmo quando o loadout LAN usa `NoRanged` e `NoMagic`.
Depois da inicialização normal dos controles, a arena independente agora chama
`ShowRaidCharge(false)` exclusivamente no modo LAN. Soco, chute, arma de longo
alcance e magia mantêm o comportamento original.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-214-health-spatial-no-raid-button.apk`
- SHA-256: `3887A6160520B0CA78ABDE19F93E948C6939D241E995D422B95F3C06C1560FAC`

Passaram 103 testes Python e a assinatura APK foi validada nos esquemas v2/v3.
A biblioteca ARM64 empacotada contém os marcadores de sincronização do HUD,
reconciliação espacial e ocultamento da carga de incursão. O gate manual deve
confirmar: barras diminuindo nas duas telas, ausência do botão extra e duas
trocas de round sem posição inicial quebrada ou perda de movimentação.

### Candidata p215: isolamento visual do loadout e reconciliação apenas em X

O teste manual da p214 confirmou a correção da barra de vida e a remoção do
controle de incursão. O equipamento de P2 também ficou idêntico nas duas telas,
mas P1 apareceu com arma, armadura e elmo diferentes entre os aparelhos e
flutuou em uma das instâncias.

Os logs provaram que relay, transporte e perfis transitórios entregavam os
mesmos IDs nos dois processos. A divergência ocorria depois disso: o construtor
de cópia de `PlayerProfile` conservava a referência para a lista mutável de
recursos do modelo no offset `0x28`. Ao reconstruir o modelo do clone LAN, cada
aparelho ainda reutilizava recursos provenientes do próprio save. As listas de
perks nos offsets `0x1B0`, `0x1B8` e `0x1C0` apresentavam o mesmo risco de
compartilhamento.

A p215 cria contêineres e arrays independentes para essas quatro listas antes
de aplicar o equipamento ou remover encantamentos. Assim, a reconstrução do
modelo não depende do save local e a limpeza de perks não altera o perfil
persistente. A reconciliação espacial passou a sincronizar somente o eixo X,
necessário para distância de arremesso e golpes críticos. Y e Z são preservados
no espaço local de cada modelo, evitando elevar o lutador acima do piso quando
os equipamentos têm limites visuais diferentes.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-215-isolated-equipment-x-axis.apk`
- SHA-256: `81F5F6BA48F01244CD57D2E357BEC77FF6622E0D0CB1E8E081E13E5347A22D8F`

Passaram 105 testes Python e a assinatura APK foi validada nos esquemas v2/v3.
O gate manual deve confirmar: P1 e P2 com o mesmo equipamento nas duas telas,
ambos apoiados no piso, barras de vida diminuindo, ausência do botão de incursão
e pelo menos uma troca de round sem regressão de movimento.

### Candidata p216: guarda final do loadout de P1 no Fighter

O teste manual da p215 confirmou que vida, posição vertical e equipamento de P2
permaneceram corretos. P1, contudo, voltou a divergir entre os aparelhos. Os
logs desta luta mostraram duas fases distintas: na primeira construção, P1
possuía exatamente Espada Ninja, Armadura de Kendo e Sem Elmo nos dois processos;
na reconstrução de `PreFight`, o mesmo perfil transitório passou a conter os
itens do save local. No host surgiram bastões, armadura verde e chapéu cônico;
no convidado, adagas, armadura acolchoada e elmo triangular. P2 permaneceu
correto porque já era reconstruído pela fábrica `RANDOM_EQUIPMENT` interceptada.

A p216 reaplica o snapshot mundial autoritativo no último ponto anterior à
cópia física feita pelo construtor de `Fighter`. A guarda só aceita os ponteiros
dos dois perfis transitórios registrados pela arena: P1 recebe o snapshot da
esquerda e P2 o snapshot da direita. Perfis auxiliares e o `PlayerProfile`
persistente não são modificados. A condição usa toda a janela de bloqueio de
equipamento LAN, pois a reconstrução problemática ocorre depois que a flag
curta de criação inicial já foi encerrada.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-216-p1-final-loadout-guard.apk`
- SHA-256: `085304713C3F9A10F1D909B69E99F9DB594CAEB009C0B53561F483C6AE80A117`

Passaram 106 testes Python e a assinatura APK foi validada nos esquemas v2/v3.
O gate manual principal é confirmar que Espada Ninja, Armadura de Kendo e Sem
Elmo de P1 aparecem de forma idêntica nas duas telas, enquanto P2, vida, piso e
movimentação continuam sem regressão.

### Candidata p217: reinicialização visual da vida entre rounds

O teste manual da p216 confirmou o equipamento correto de P1 e P2, a redução
normal da vida e a estabilidade da luta. Na troca para o segundo round, porém,
a barra esquerda da instância convidada conservou visualmente a vida baixa do
round anterior, embora a vida real tivesse sido restaurada.

Os logs confirmaram a separação entre estado e apresentação: no convidado, P1
foi escrito de `0.204127401` para `1.0`; em seguida os dois Fighters foram
amostrados com HP `1.0` e a época avançou de 1 para 2. Portanto combate,
transporte e reset nativo estavam corretos. O valor antigo permaneceu apenas
nos floats animados de `PlayerLifeBar`.

A p217 acompanha a época já usada pelo protocolo de combate. Quando ela avança,
o espelho de HP é invalidado para reenviar os dois valores aos perfis
transitórios e os campos visuais `value` e `hitValue` das barras esquerda e
direita são reiniciados em `1.0`. Essa rotina não escreve na vida dos Fighters,
não toca no save e não é executada durante dano normal no mesmo round.

APK gerada, assinada e deliberadamente não instalada:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-217-round-hud-health-reset.apk`
- SHA-256: `9D3FC11707D45171EE1F24E39E2C8421B69DB369B38662CF7C41F81921585D80`

Passaram 106 testes Python e a assinatura APK foi validada nos esquemas v2/v3.
O gate manual é encerrar um round com pelo menos um jogador ferido e confirmar
que as duas barras aparecem cheias no início do round seguinte, voltando a
diminuir normalmente depois do primeiro golpe.

### Reteste da p217: efeitos de encantamento ainda visíveis

Em 02/12/2026, um novo teste manual relatou dois efeitos distintos: Frenesi
proveniente da arma e Shielding proveniente da armadura. Frenesi apareceu
simultaneamente nas duas perspectivas; Shielding também foi identificado
visualmente durante o ensaio. A pendência correta abrange todos os efeitos de
encantamento, que ainda podem ser materializados durante o duelo LAN, e não
somente um perk ou um tipo de equipamento. O resultado confirma que a pendência
observada na p210 sobrevive às correções posteriores de equipamento e HUD:
limpar as listas de perks dos perfis transitórios durante a criação não cobre a
fonte tardia que materializa ou reaplica esses efeitos.

Este registro é evidência visual relatada pelo teste manual; não houve, neste
ensaio, captura adicional de `logcat`, status do relay ou diff do save. A p217
continua sendo o checkpoint de gameplay, mas ainda não pode ser considerada
isolada de encantamentos. A presença em arma e armadura indica que a investigação
deve cobrir ao menos os slots de arma, armadura e elmo. A correção deve
instrumentar o primeiro escritor do efeito depois da criação dos Fighters e
bloquear todos os caminhos de ativação de encantamentos durante a arena LAN,
sem limpar ou editar o perfil persistente.

### Expansão do catálogo de equipamentos da Definitive Edition

O catálogo aleatório atual permanece uma allowlist pequena: 8 armas, 6
armaduras e 6 opções de elmo. O inventário versionado em
`lan-multiplayer/lan_bridge/data/equipment-inventory.json` combina os IDs do
save `titan-complete`, a allowlist LAN e um snapshot da Shadow Fight Wiki. Ele
contém 755 entradas: 234 armas, 182 armaduras, 183 elmos, 93 armas de longo
alcance e 63 magias. O estado LAN ficou registrado por item: 20 `approved`, 536
`unvalidated` e 199 `blocked`.

Foram preservados 580 nomes extraídos das cinco páginas de equipamento da wiki.
Em 413 casos o arquivo de imagem fornece um candidato a ID: 273 correspondem a
IDs já conhecidos internamente e 140 foram inferidos apenas do nome do arquivo.
Os outros 167 nomes permanecem em `unmappedWikiEntries`, sem ID inventado. Os
140 candidatos ficam marcados como
`wiki-derived-id-unverified`: são candidatos plausíveis, mas não entram no
sorteio até o ID ser encontrado nos recursos da build e o item passar pelo gate
manual. A fonte comunitária aumenta a cobertura do inventário sem transformar
uma convenção de nome de imagem em garantia de compatibilidade nativa.

Decisão de escopo: a Definitive Edition incorpora os itens da Special Edition.
Entradas identificadas como `SE`/`Special Edition` são, portanto, parte do alvo
do projeto e ficam marcadas como incluídas no snapshot. Os 54 itens identificados
exclusivamente como Nintendo Switch ficam `out-of-scope-unless-runtime-confirmed`:
permanecem como referência, mas não consomem a fila normal de validação. Essa
distinção evita excluir conteúdo válido da DE sem presumir que recursos do port
de Switch existam na build Android atual.

O arquivo é reproduzível por
`lan-multiplayer/scripts/sync-equipment-wiki.py`, consolidado por
`lan-multiplayer/scripts/build-equipment-inventory.py` e protegido por testes
que conferem unicidade, ordenação, correspondência com as fontes e equivalência
entre `approved`/`randomPool` e a allowlist efetiva. O inventário não libera
automaticamente o item no sorteio.

Cada candidato deve ser validado nas duas telas, nos dois lados, após troca de
round e em uma segunda luta. Itens que dependam de magia, ranged, corpo,
esqueleto especial, chefe ou encantamento permanecem fora da allowlist segura
até existir tratamento específico. Essa separação evita transformar a expansão
do catálogo em regressão de pose, arma, controles ou sincronização.

### Catálogo de encantamentos

Os encantamentos publicados na Shadow Fight Wiki foram separados em
`lan-multiplayer/lan_bridge/data/enchantment-catalog.json`. O snapshot atual
contém 37 entradas: 8 simples, 9 médias, 12 míticas, 1 exclusiva de desafio e 7
não obtíveis ou não utilizadas. O catálogo de equipamentos registra os nomes de
encantamento declarados pela wiki; 432 peças possuem pelo menos uma associação e
36 declaram Frenesi.

O catálogo não habilita efeitos na arena. Todos permanecem `blocked`, inclusive
Frenesi, até que ativação, duração, stacks, dano, vida e deslocamento sejam
transmitidos de forma determinística. Os 50 IDs internos de perks observados no
save ficam preservados como não mapeados, pois semelhança nominal não prova
equivalência entre o ID nativo e o nome público.
