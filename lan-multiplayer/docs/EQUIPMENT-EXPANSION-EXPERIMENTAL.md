# Expansão experimental de equipamento e magia

## Estado

Implementação e APK candidata p218 concluídas em 03/12/2026. A validação manual
dos itens nos dois aparelhos continua em andamento. O pool validado anterior
permanece inalterado, mas a interface web do relay abre em
`expanded`/`EQUIPAMENTO EXPANDIDO` por padrão para esta etapa de triagem; o
operador ainda pode voltar a `random` ou `standard` antes da luta.

## Motivação

O inventário versionado contém centenas de IDs, mas presença no save ou na wiki
não prova que um item materializa modelo, moveset, controles e efeitos de forma
correta nas duas simulações. Promover todo o inventário diretamente ao sorteio
validado tornaria impossível identificar qual item introduziu uma regressão.

A expansão foi isolada em um terceiro modo:

- `standard`: configuração canônica, sem magia;
- `random`: os 20 itens do pool já utilizado pelo checkpoint, sem magia;
- `expanded`: catálogo dos Atos I-III, candidatos adicionais preservados e
  magia, todos destinados a validação manual.

## Cobertura dos Atos I-III

O recorte de loja dos níveis 1 a 18 foi cruzado com o inventário interno e com
o snapshot da wiki. Itens marcados somente como Nintendo Switch foram excluídos;
itens da Special Edition foram mantidos porque fazem parte da Definitive Edition.

| Ato | Níveis | Armas | Armaduras | Elmos | Total |
| --- | --- | ---: | ---: | ---: | ---: |
| I | 1–6 | 8 | 8 | 8 | 24 |
| II | 7–12 | 12 | 9 | 9 | 30 |
| III | 13–18 | 10 | 10 | 9 | 29 |
| **Total** | **1–18** | **30** | **27** | **26** | **83** |

As listas normativas ficam em `ACTS_1_TO_3_WEAPONS`,
`ACTS_1_TO_3_ARMORS` e `ACTS_1_TO_3_HELMS`, em `equipment.py`. Além dessas 83
peças, o modo expandido preserva 11 candidatos do lote anterior que ficam fora
desse recorte: 3 armas, 5 armaduras e 3 elmos. Assim, o sorteio expandido possui
94 peças de equipamento e 7 magias.

### Evidência e exceções

Dos 83 itens dos Atos I-III, 79 aparecem no save de referência. Quatro têm ID
derivado do catálogo da wiki e ainda não foram confirmados no runtime desta
build:

- `WEAPON_HW16_SCYTHE` — Dissecador de Esperanças, Special Edition;
- `WEAPON_HW16_SICKLES` — Dor e Pânico, Special Edition;
- `ARMOR_VAL17_MANTLE` — Manto Poético, Special Edition;
- `WEAPON_SUPER_DADAO` — Devastador.

Esses quatro recebem `runtime-presence-unconfirmed` no inventário. Sua inclusão
é deliberada para completar os Atos I-III nesta candidata, mas continua sujeita
a falha de materialização e não equivale a validação.

### Magias

- `MAGIC_BOMB` — Explosão Sombria;
- `MAGIC_CYBER_DRAGON_RAY` — Reator de Isótopos;
- `MAGIC_DEATH_RAY` — Raio de Força;
- `MAGIC_ENERGY_BALL` — Bola de Energia;
- `MAGIC_LIGHTNING_ARROW` — Flecha de Relâmpago;
- `MAGIC_WATER_BALL` — Bola de Água;
- `MAGIC_WAVE` — Onda de Força.

Equipamentos “super” dos três atos também foram incluídos. Seus encantamentos
não são transportados pelo protocolo, porém o vazamento tardio de efeitos do
save ainda é uma pendência conhecida; Frenesi e Shielding já foram observados.

## Protocolo

O envelope geral continua na versão 1. O payload `MATCH_CONFIG` passa da versão
2 para a versão 3 e transporta oito strings ASCII:

1. arma, armadura, elmo e magia de P1;
2. arma, armadura, elmo e magia de P2.

Cada campo continua limitado a 32 bytes. O fingerprint continua sendo os oito
primeiros bytes do SHA-256 do payload completo. Uma bridge antiga rejeitará a
versão 3, evitando aplicar somente parte do loadout.

Arma de longo alcance permanece fixada em `NoRanged`. Encantamentos continuam
fora do payload e devem ser removidos dos perfis transitórios.

## Inventário

O inventário distingue três estados relevantes:

- `approved` + `randomPool=true`: pool validado anterior;
- `approved` ou `experimental` + `expandedPool=true`: item selecionável somente
  no modo expandido; itens aprovados que pertencem aos Atos I-III podem aparecer
  nos dois pools;
- `unvalidated`/`blocked`: não selecionável pelo relay.

Um item experimental não é promovido automaticamente depois de compilar. A
promoção exige evidência manual nas duas perspectivas.

## Validação automatizada

Em 03/12/2026:

- 126 testes Python passaram, incluindo o estado expandido padrão do relay e a
  proteção do decodificador Android para os oito campos do protocolo v3;
- o inventário foi reproduzido com 755 itens: 20 `approved`, 86
  `experimental`, 457 `unvalidated` e 192 `blocked`;
- todas as fontes Java da bridge compilaram com Java 8 contra `android-36.1`;
- `app.js` passou em `node --check`;
- `git diff --check` não apontou erro de whitespace.

Esses resultados validam contrato e build de fonte; não validam recursos,
movesets, magia, dano ou sincronização dentro do jogo.

### Build candidata p218

Em 03/12/2026, o gerador web local produziu a primeira candidata completa com
essa cobertura:

- arquivo: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-218.apk`;
- tamanho: `1.123.258.245` bytes;
- SHA-256: `1291BC1471C4099A6EB28E6EFCDAF7D6BEE84F14AAD6CC251E4B28F1AED8CFFC`;
- assinatura APK v2 e v3 verificadas, com um assinante;
- flags preservadas: `SF2LAN_EXPERIMENT_HEALTH_AUTHORITY` e
  `SF2LAN_EXPERIMENT_MODEL_TRANSLATION`;
- nenhuma instalação foi executada pelo gerador.

O primeiro uso funcional do gerador também revelou que os scripts PowerShell
dependiam de conversão implícita de `PathInfo` ao resolver a área de trabalho.
Os scripts completo e incremental passaram a aceitar de forma explícita tanto
caminhos relativos quanto absolutos. A integração ganhou um teste de regressão
e a suíte do gerador passou de seis para sete testes.

A criação e assinatura da p218 comprovam o empacotamento do catálogo e do
protocolo v3, mas não promovem os quatro IDs ainda não confirmados nem substituem
o gate manual abaixo.

Em seguida, a p218 foi instalada com preservação de dados nas duas instâncias
MuMu e ambas retornaram `Success`. Nesta execução, o MuMu expôs os endpoints ADB
`127.0.0.1:5555` e `127.0.0.1:5557`, em vez dos aliases antigos
`emulator-5554` e `emulator-5556`. `dumpsys package com.sf2.de` confirmou
`versionName=2.41.9`, `versionCode=30000102` e horários de atualização novos nas
duas instâncias. Isso confirma somente instalação; o comportamento em luta ainda
depende do gate manual.

### Regressão de conexão encontrada na p218

No primeiro ensaio com o relay iniciado em `expanded`, os dois clientes
conectaram, receberam a configuração com `WEAPON_AXES` para P1 e
`WEAPON_SUPER_KUSARIGAMA` para P2 e pararam de enviar heartbeat. O relay manteve
os slots ocupados e recusou as novas tentativas como `sala cheia` até expirar P1
e P2 após 15 segundos. Não havia processo duplicado nem conflito na porta UDP
24190.

Os dois `sf2lan-status.json` registraram a mesma causa:
`java.lang.ArrayIndexOutOfBoundsException: length=6; index=6`. O protocolo v3
transporta oito IDs (arma, armadura, elmo e magia de cada jogador), mas
`LanMatchConfig.decode()` ainda alocava `String[6]`. A correção usa a constante
única `ITEM_FIELD_COUNT = 8` para os vetores de tamanhos e campos e adiciona um
teste de regressão de fonte. A p218 permanece reprovada para o gate de conexão;
uma nova build deve ser gerada e validada antes do teste de combate.

### Reprodução confirmada e aparente remapeamento UDP

Depois de reiniciar o relay com hardening de endpoint, a p218 instalada voltou a
exibir P1/P2, mas entrar com a segunda instância ainda fazia a primeira cair. Em
algumas tentativas os dois cartões apareciam conectados, enquanto ambos os
lobbies indicavam procura de sala e o botão de iniciar luta permanecia
desabilitado.

O snapshot HTTP e o log do relay mostraram a sequência determinística: P1 e P2
entravam, novos `HELLO` chegavam com outra porta de origem em `127.0.0.1`, o
relay respondia `sala cheia` e, 15 segundos depois, expirava os endpoints
antigos. Isoladamente, isso sugeria remapeamento da NAT do MuMu.

Porém, `sf2lan-status.json` e `adb logcat` das duas VMs registraram repetidamente
`ArrayIndexOutOfBoundsException: length=6; index=6` em
`LanMatchConfig.decode()`. Cada nova porta era criada quando o transporte
reiniciava depois desse crash; portanto, o remapeamento não era a causa primária
da queda observada. A p218 instalada ainda contém o vetor de seis campos.

A comparação com `abbd10e83af5fa248bc52f8374732299503deacd` esclareceu por que
a versão antiga funcionava: naquele commit, relay e APK compartilhavam o
`MATCH_CONFIG` v2 de seis campos. A versão atual envia v3 com oito campos para
incluir magia. A fonte Java atual já usa `ITEM_FIELD_COUNT = 8`, mas essa fonte
ainda precisa entrar em uma nova APK.

O hardening de NAT permanece válido para um problema independente:

1. a bridge envia `modelo|ANDROID_ID` no `HELLO` e a UI continua mostrando
   somente o modelo;
2. o relay migra todo o estado do participante para o novo endpoint sem mudar a
   posição no dicionário que define P1/P2.

Perfis, configuração de luta, ACKs e a fila de ações atrasadas acompanham a
migração. APKs antigas com nome baseado somente no modelo recebem uma
compatibilidade limitada quando a sala já está cheia e a correspondência é
única. Em 03/12/2026, 129 testes Python passaram; os testes com identidade
estruturada e modelo legado substituem a porta de P1 e confirmam que ele
continua P1 e que P2 não é removido. Ainda assim, o próximo gate exige uma nova
APK contendo o decodificador v3 corrigido; reiniciar somente o relay não corrige
a p218 instalada.

### Build candidata p219: decodificador corrigido no APK

Em 03/12/2026, a API do build-generator (`127.0.0.1:8768`) gerou a p219 em
modo completo, partindo do original homologado. Base de código: `6d2e608` com
as alterações locais de identidade/reconexão descritas acima. A build recompila
Java e ARM64, preservando `ExperimentalHealthAuthority` e
`ExperimentalModelTranslation`, sem flags extras de diagnóstico.

- Arquivo: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-219.apk`.
- Tamanho: `1.123.258.245` bytes.
- SHA-256: `505B2E2FB8B0B0C539EEF926405B77D130EBCD9C798CED301141ECF10C135B61`.
- Assinatura v2/v3 verificada pelo gerador.
- Teste Java executado com os loadouts do último erro: round-trip dos oito
  campos, preservação do fingerprint e magia de P2, rejeição de payload truncado.
- Inspeção com `dexdump` do `classes8.dex` extraído da APK final confirmou
  `const/16 v0, #int 8`, ambos os `new-array` usando esse tamanho e leitura do
  índice 7. A correção foi verificada no binário, além da fonte.
- Evidências locais: `build/match-config-check/` e `build/p219-verification/`.

Nenhuma instalação foi executada. O usuário instalará a candidata nas duas VMs.
O próximo gate é conectar P1/P2, confirmar `sessionReady` e liberação de iniciar
luta, sem exceção em `LanMatchConfig.decode`, antes de testar combate.

### Retorno manual após entrega da p219

Em 03/12/2026, o usuário relatou conflito entre movimentos de algumas armas e
sincronização de posição, também observado em builds anteriores ao usar arsenal
além do Ato I. Os IDs e a causa técnica ainda não foram isolados. Relatou ainda
que, ao reiniciar o round, a vida de um personagem na instância 2 permaneceu
visualmente reduzida. Isso reabre o defeito de reset da HUD; HP real e lado
mundial afetado ainda precisam ser auditados. A hash instalada não foi conferida
neste retorno, associado por contexto à p219 entregue acima.

Decisão: testar arma por arma e depois implementar um seletor de Atos I–VII no
relay. Ato I usa somente seus equipamentos, sem ranged/magia; Ato II adiciona
ranged e mantém magia desativada; Atos III–VII habilitam os dois slots, sempre
restringindo o pool ao ato escolhido. O contrato v3 ainda não transporta ranged.
O [plano detalhado](ACT-EQUIPMENT-VALIDATION-PLAN.md) registra a matriz, os gates
e as dependências. Trata-se de planejamento; nenhuma expansão foi aplicada.

## Gate manual obrigatório

Para cada combinação sorteada no modo expandido:

1. confirmar os quatro slots de P1 nas duas telas;
2. confirmar os quatro slots de P2 nas duas telas;
3. executar movimento, todos os golpes da arma e magia de cada jogador;
4. verificar botão, carga, disparo, dano e efeito visual da magia;
5. provocar `CRITICAL`, knockback, parede e troca de lado;
6. concluir pelo menos dois rounds e verificar reset de vida/HUD;
7. iniciar uma segunda luta sem reiniciar jogo ou relay;
8. confirmar ausência de Frenesi, Shielding e qualquer outro encantamento;
9. comparar o save antes/depois;
10. registrar seed, IDs, build, logs e resultado por item.

Se um item produzir modelo ausente, pose incorreta, flutuação, moveset divergente,
botão indevido, magia unilateral ou perda de sincronização, ele deve ser removido
do pool expandido ou marcado com motivo de bloqueio específico. O pool `random`
validado não deve ser alterado durante essa triagem.
