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
