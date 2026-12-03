# Shadow Fight 2 LAN — Technical Design Document

**Documento:** TDD — Technical Design Document  
**Projeto:** Shadow Fight 2: Definitive Edition — LAN Multiplayer  
**Data-base:** 2026-12-03
**Versão documentada:** `main` em `24c0bb7` — protótipo p217  
**APK-alvo:** Shadow Fight 2: Definitive Edition `2.41.9` (`com.sf2.de`, `arm64-v8a`)  
**Estado:** protótipo experimental funcional, ainda não pronto para distribuição final

---

## 1. Finalidade deste documento

Este documento é a fonte central de design técnico do projeto. Ele consolida o
estado atual do código, as decisões que sobreviveram aos protótipos anteriores,
os contratos que não podem regredir e as dívidas ainda abertas.

Os documentos em [`lan-multiplayer/docs`](../lan-multiplayer/docs/) continuam
válidos como diário de engenharia reversa, evidência e histórico de protótipos.
Quando houver conflito, a precedência é:

1. comportamento do código no commit indicado no cabeçalho;
2. este TDD;
3. documento específico do protótipo mais recente;
4. README e documentos de protótipos antigos.

O TDD deve ser atualizado quando uma mudança alterar arquitetura, protocolo,
autoridade, persistência, build, segurança, invariantes ou critérios de
aceitação. Ajustes puramente visuais podem permanecer documentados no laboratório
correspondente.

## 2. Visão do produto

O projeto injeta um modo de duelo LAN em duas cópias legítimas e compatíveis de
Shadow Fight 2: Definitive Edition. Cada aparelho executa uma simulação local do
jogo, recebe os controles do outro jogador e converge para uma única partida por
meio de um protocolo UDP e de pontos de autoridade explícitos.

O modo LAN não é o modo Duelo original redirecionado. Ele abre uma arena
transitória própria a partir do lobby LAN, mantém as regras de campanha fora da
partida e usa um relay no computador para coordenar dois clientes quando a rede
dos emuladores impede comunicação direta confiável.

### 2.1 Objetivos

- permitir uma luta local entre exatamente dois jogadores;
- manter P1 no lado esquerdo e P2 no lado direito nas duas telas;
- preservar controles, ações, dano, vida, rounds e resultado de forma coerente;
- suportar pausa, retomada e saída voluntária sincronizadas;
- isolar a luta LAN do save, das recompensas e da progressão da campanha;
- permitir equipamento padrão ou aleatório, distinto por jogador e autoritativo;
- manter relay e interface web simples, locais e sem dependências de nuvem;
- preservar o APK original, os saves e os artefatos proprietários fora do Git.

### 2.2 Não-objetivos atuais

- matchmaking pela internet ou serviço público de salas;
- servidor autoritativo que execute a física completa do jogo;
- suporte a mais de dois jogadores;
- compatibilidade com outras versões, ABIs ou ports do jogo;
- magia, arma de longo alcance, corpos especiais ou equipamento de chefes no
  sorteio inicial;
- distribuição do APK, recursos ou dumps proprietários do jogo;
- sistema antitrapaça ou criptografia de tráfego;
- recompensas ou progressão por partidas LAN.

## 3. Invariantes do produto

As regras abaixo são contratos, não preferências de implementação.

1. **O APK e o save originais nunca são sobrescritos pela build.**
2. **O Duelo original continua independente.** O lobby LAN não simula cliques,
   cooldown ou settlement do Duelo.
3. **O save não fornece o estado efetivo da luta LAN.** Perfis usados na arena
   são clones transitórios; itens e perks persistentes não podem reaparecer.
4. **P1 é o lutador mundial esquerdo; P2 é o direito.** O papel não muda com a
   câmera ou com o aparelho.
5. **Cada jogador é dono do próprio controle, ação e estado de combate.** O peer
   reproduz o que recebeu, sem ecoar o evento como se fosse local.
6. **Configuração de partida é idêntica nos dois aparelhos.** O relay envia IDs
   explícitos e exige confirmação por fingerprint.
7. **Eventos confiáveis são idempotentes.** Retransmissão não pode duplicar
   início, pausa, golpe, round ou resultado.
8. **Uma luta usa o mesmo equipamento em todos os rounds.** Um novo sorteio só
   é aceito antes da luta seguinte.
9. **A arena LAN não concede moedas, experiência ou progresso.** Qualquer
   exceção observada é defeito crítico de isolamento.
10. **A ausência da sessão LAN preserva o jogo original.** Hooks devem ficar
    inertes quando a sessão não estiver armada.

## 4. Estado funcional no p217

### 4.1 Confirmado em testes anteriores

- lobby LAN dentro do jogo;
- relay UDP para duas instâncias e interface web local;
- papéis P1/P2, handshake de perfil, configuração e início coordenado;
- arena independente aberta sem entrar no Duelo original;
- IA dos lutadores LAN suprimida;
- controles nativos dos dois jogadores reproduzidos nas duas telas;
- ações, posição horizontal, dano, vida, rounds e resultado sincronizados;
- pausa/retomada bilateral e saída voluntária por desistência/W.O.;
- mensagens `CRITICAL`, `HEAD HIT`, `COMBO` e `SHOCK` no protocolo;
- equipamento padrão ou aleatório enviado pelo relay;
- arma, armadura e elmo de P1 e P2 materializados no lado correto;
- remoção do botão de carga de incursão da arena LAN;
- HUD de vida ligado aos perfis transitórios sem escrever no save;
- correção do congelamento entre rounds por geração de relógio;
- isolamento dos contadores auditados `LongRounds`, `PerfectRound` e
  `TournamentsBeaten` por bloqueio de `CurrentValue` durante a arena LAN.

### 4.2 Mudança específica do p217

O p217 corrige uma divergência apenas visual: depois da troca de round, os
Fighters já voltavam a HP `1.0`, mas uma barra podia conservar os floats animados
do round anterior. Quando a época de combate avança, os valores `value` e
`hitValue` das duas barras são reiniciados e o espelho de HP é invalidado para
ser publicado novamente.

O APK gerado e ainda sujeito a gate manual está documentado em
[`DUEL-LAN-SEPARATION.md`](../lan-multiplayer/docs/DUEL-LAN-SEPARATION.md):

- arquivo: `Shadow-Fight-2-Definitive-Edition-LAN-prototype-217-round-hud-health-reset.apk`;
- SHA-256: `9D3FC11707D45171EE1F24E39E2C8421B69DB369B38662CF7C41F81921585D80`;
- validação automatizada registrada: 106 testes Python e assinatura APK v2/v3.

### 4.3 Pendências conhecidas

| Pendência | Impacto | Estado |
| --- | --- | --- |
| Conquista `CUIDADOSO` ainda pode ser concedida | viola isolamento completo do save/progresso | reproduzida na p210; caminho de conquistas ainda não interceptado |
| Efeitos de encantamento ainda aparecem | estado visual/gameplay pode herdar qualquer efeito persistente | em 02/12/2026 foram observados Frenesi proveniente da arma e Shielding proveniente da armadura; a pendência abrange todos os encantamentos, a limpeza de perks em clones é insuficiente e a fonte tardia ainda não foi localizada |
| W.O. por processo morto ou perda de rede | peer restante pode não convergir para terminal | saída voluntária funciona; falta janela de graça para falha abrupta |
| Reset visual da HUD entre rounds | barra conserva vida reduzida do round anterior | reproduzido pelo usuário no retorno da p219: instância 2 permanece visualmente ferida; HP real e lado mundial ainda precisam de auditoria |
| Movimentos de armas versus sincronização de posição | algumas armas apresentam movimento divergente | relato após p219 e em builds anteriores com arsenal além do Ato I; exige triagem arma por arma e identificação dos IDs |
| Seletor de equipamentos por Atos I–VII no relay | restringir sorteio e habilitar slots por ato | planejado: Ato I sem ranged/magia; Ato II com ranged e sem magia; Atos III–VII com ambos; não implementado |
| Normalização real de atributos por nível | itens têm tier acordado, mas atributos internos não estão comprovadamente normalizados | `match_level` existe no protocolo; aplicação nativa completa permanece pendente |
| Pool expandido dos Atos I-III com magia | novos modelos, movesets, itens super e carga de magia podem divergir entre as simulações | 83 peças de loja dos níveis 1–18, 11 candidatos anteriores e 7 magias estão isolados no modo `expanded`; ainda falta gate manual por item |
| Catálogo completo de equipamentos da Definitive Edition | os Atos IV–VII e parte do conteúdo especial ainda não entram no sorteio | inventário geral existe, mas a cobertura selecionável foi fechada somente para os Atos I–III; expansão posterior continua item a item |
| Revanche/teardown prolongado | estado residual pode aparecer em ciclos incomuns | requer matriz repetida lobby → luta → resultado → lobby → luta |
| Rede host/cliente direta em aparelhos físicos | relay/MuMu é o caminho mais validado | requer ensaio em dois celulares na mesma LAN |

## 5. Contexto do sistema

O sistema possui três processos ativos e duas categorias de ferramentas:

| Elemento | Processo | Responsabilidade |
| --- | --- | --- |
| Jogo Android P1 | processo Unity/IL2CPP + bridge Java | captura P1, simula a arena, aplica estado remoto e apresenta a luta |
| Jogo Android P2 | processo Unity/IL2CPP + bridge Java | captura P2, simula a arena, aplica estado remoto e apresenta a luta |
| Relay Python | PC Windows | registra dois endpoints, distribui papéis, configura a partida e encaminha UDP |
| Interface web do relay | navegador + HTTP local | controla relay/equipamento e apresenta estado e logs |
| Toolchain de build/teste | PowerShell, Java, Android SDK/NDK, Python | gera, assina, valida e instala protótipos |

O relay não executa física, dano ou IA. Ele é autoridade de sala e configuração,
além de encaminhador de tráfego. A autoridade de gameplay permanece dividida
entre os dois clientes.

## 6. Arquitetura por componente

### 6.1 Hook nativo ARM64

Arquivo principal:
[`sf2_lan_hook.c`](../lan-multiplayer/lan_bridge/android/native/sf2_lan_hook.c).

Responsabilidades:

- resolver símbolos, classes e métodos IL2CPP da versão suportada;
- instalar hooks apenas nos RVAs mapeados para a Definitive Edition 2.41.9;
- capturar entrada, ação, relógio, vida, rounds, posição e resultado;
- suprimir IA durante a sessão LAN;
- criar/configurar a arena independente;
- clonar perfis transitórios e aplicar loadouts autoritativos;
- impedir fallback tardio para itens, perks e regras do save;
- aplicar ação, combate, posição e pausa recebidos na thread correta;
- coordenar época de combate, terminal e pacing;
- expor JNI para a bridge Java.

Os módulos de estado com testes C ficam em headers separados, incluindo
`sf2_action_lifecycle.h`, `sf2_action_timing.h`, `sf2_combat_epoch.h`,
`sf2_combat_terminal.h`, `sf2_round_pacing.h` e
`sf2_hit_notice_protocol.h`.

As funcionalidades de autoridade de HP e tradução espacial são guardadas por
defines de build (`SF2LAN_EXPERIMENT_HEALTH_AUTHORITY` e
`SF2LAN_EXPERIMENT_MODEL_TRANSLATION`). Uma build de validação só é equivalente
ao checkpoint documentado se preservar os mesmos defines usados naquele APK.

### 6.2 Bridge Android/Java

Diretório:
[`android/src/com/sf2/lan`](../lan-multiplayer/lan_bridge/android/src/com/sf2/lan/).

| Classe | Papel |
| --- | --- |
| `LanBootstrapProvider` | inicia a integração cedo pelo `ContentProvider` não exportado |
| `LanNativeBridge` | contrato JNI, conversão e acesso thread-safe ao estado nativo |
| `LanTransport` | máquina de estados UDP, retransmissões, status e handshakes |
| `LanRoomOverlay` | lobby LAN desenhado dentro do jogo |
| `LanControllerOverlay` | controle diagnóstico legado; não é a UI final da luta |
| `LanFighterProfile` | perfil transportável, sem moedas ou progresso |
| `LanMatchConfig` / `LanEquipmentPreset` | loadouts explícitos e validação local |
| `LanFightConfig` | identidade da arena criada pelo jogo |
| `LanFightState` / `LanFightAuthority` | snapshots de observação e autoridade |
| `LanFightStateComparison` | telemetria de divergência entre os peers |
| `MiniSvgPathParser` | renderização dos ícones vetoriais embutidos no lobby |

O bootstrap injeta permissões de rede e registra o provider com
`android:exported="false"`. A bridge é compilada para bytecode Java 8, convertida
com D8 e empacotada em dex próprio.

### 6.3 Protocolo Python de referência

Arquivos principais:

- [`protocol.py`](../lan-multiplayer/lan_bridge/protocol.py): envelope, tipos,
  validação e estruturas comuns;
- [`combat.py`](../lan-multiplayer/lan_bridge/combat.py): snapshot de HP/terminal;
- [`peer.py`](../lan-multiplayer/lan_bridge/peer.py): host/cliente de diagnóstico;
- [`relay.py`](../lan-multiplayer/lan_bridge/relay.py): relay coordenado de dois jogadores;
- [`equipment.py`](../lan-multiplayer/lan_bridge/equipment.py): catálogo seguro e sorteio reproduzível.

A implementação Python é também o oráculo dos testes de serialização. Mudanças
no protocolo exigem atualização equivalente em `LanTransport.java` e testes de
compatibilidade nos dois sentidos.

### 6.4 Relay e interface web

[`relay_web.py`](../lan-multiplayer/lan_bridge/relay_web.py) executa:

- `LanRoomRelay` em thread dedicada;
- servidor HTTP multithread em `127.0.0.1:8765` por padrão;
- estado compartilhado protegido por `RLock`;
- fila de comandos para trocar modo/seed na thread do relay;
- log circular limitado a 250 eventos;
- descoberta dos IPv4 locais úteis.

Rotas atuais:

| Método | Rota | Função |
| --- | --- | --- |
| `GET` | `/api/state` | snapshot completo da sala, jogadores, loadouts e logs |
| `POST` | `/api/start` | valida código/porta e inicia o relay UDP |
| `POST` | `/api/stop` | solicita encerramento |
| `POST` | `/api/logs/clear` | limpa o log visual |
| `POST` | `/api/equipment/mode` | alterna `standard`/`random` antes da luta |
| `POST` | `/api/equipment/reroll` | cria nova seed antes da luta |

O front-end usa HTML, CSS e JavaScript sem framework em
[`lan_bridge/web`](../lan-multiplayer/lan_bridge/web/). O laboratório visual em
[`lab/Relay-UI-Lab`](../lab/Relay-UI-Lab/) não abre portas nem altera o relay;
ele é somente protótipo de interface.

No MuMu, a NAT do host pode trocar a porta UDP de origem sem que o processo
Android tenha mudado. Por isso, a bridge nova envia no `HELLO` a identidade
`modelo|ANDROID_ID`. O relay separa o nome visível dessa identidade, migra o
endpoint e todo o estado por jogador para a nova porta e preserva a ordem de
entrada, portanto P1/P2 não mudam. Para bridges antigas, cujo `HELLO` contém
somente o modelo, a migração só ocorre quando a sala já está cheia e existe um
único participante com o mesmo valor; dois aparelhos de modelo igual continuam
exigindo a bridge com identidade estruturada.

### 6.5 Lobby Android e laboratório visual

O lobby de produção é construído programaticamente por `LanRoomOverlay` para
evitar depender de recursos Android complexos injetados. O design deriva do
[`LAN-UI-Lab`](../lab/LAN-UI-Lab/), mas os dois não compartilham runtime.

Regras de UI relevantes:

- código de sala com exatamente quatro caracteres ASCII alfanuméricos, convertido
  para maiúsculas;
- modal oculta o gatilho flutuante enquanto está aberto;
- clique fora fecha o modal;
- somente P1 pode solicitar início;
- início depende de dois jogadores e configuração confirmada;
- campos relevantes ficam bloqueados durante a luta;
- o design usa a fonte `assets/fonts/sakkal-majalla-bold.ttf` e ícones vetoriais.

### 6.6 Ferramentas auxiliares

- [`mumu-installer`](../mumu-installer/) usa uma interface HTML/CSS/JavaScript
  servida pelo backend Python apenas em `127.0.0.1:8767`. Ela lista APKs de
  `dist/`, exige confirmação e instala o selecionado sequencialmente apenas em
  `emulator-5554` e `emulator-5556` com `adb install -r -d`, sem desinstalar nem
  limpar dados;
- [`save-manager`](../save-manager/) é o projeto original de edição/backup de
  saves e hoje funciona como ferramenta auxiliar. A interface funcional usa o
  frontend aprovado em HTML, CSS e JavaScript, servido apenas em
  `127.0.0.1:8766` pelo backend Python de biblioteca padrão;
- [`build-generator`](../build-generator/) usa o frontend aprovado no
  `LAN-Build-UI-Lab`, servido por uma API Python somente em
  `127.0.0.1:8768`. Ele valida base, hash, toolchain, perfil e saída antes de
  chamar os scripts PowerShell em uma cópia de trabalho exclusiva. A ferramenta
  nunca executa ADB, nunca instala APK e recusa substituir uma saída existente;
- [`scripts/compare-lan-save.py`](../lan-multiplayer/scripts/compare-lan-save.py)
  compara semanticamente snapshots de `users.xml`;
- scripts de auditoria e evidências em `docs/evidence` preservam descobertas de
  engenharia reversa sem versionar o APK ou dumps proprietários.

O laboratório do Save Manager continua como referência visual isolada e simula
presets, campanha e nível, recursos, oito conjuntos e estados ADB. A versão
funcional copia esse frontend para `save_manager/web/`, mas mantém geração,
validação, backup e aplicação no backend Python existente. O servidor aceita
somente conexões locais, exige confirmação explícita e regenera/valida o XML
antes de delegar a aplicação ao fluxo ADB com backup automático.

Os favicons seguem a mesma identidade das interfaces: o Save Manager usa o
disco circular, LAN/relay usam a topologia de rede circular, o instalador MuMu
usa o pacote validado e o gerador de build usa a ferramenta circular. Os SVGs canônicos ficam em `assets/icons/favicons/` e
são reutilizados pelas versões funcionais e pelos laboratórios, evitando cópias
visuais divergentes.

As ferramentas web locais compartilham também convenções operacionais de
interface: margem superior de 24 px em desktop, título identificável na janela
PowerShell, ícone do cabeçalho coerente com o favicon e remoção de avisos
redundantes abaixo da janela principal. Mensagens dinâmicas ocupam uma faixa
própria, sem disputar espaço horizontal com botões. No gerador de build, os
diagnósticos permanecem sempre visíveis e checkboxes obrigatórios usam contraste
próprio mesmo quando bloqueados. No instalador MuMu, a lista de builds tem altura
limitada para manter seleção, execução e atividade no mesmo quadro visual.

O laboratório [`LAN-Build-UI-Lab`](../lab/LAN-Build-UI-Lab/) permanece como
referência visual isolada. O frontend aprovado foi copiado para
[`build_generator/web`](../build-generator/build_generator/web/) e conectado a
uma API HTTP local. A decisão arquitetural é manter geração e instalação
separadas: o gerador valida hash da base, compatibilidade do modo, toolchain,
perfil Java/nativo e caminho de saída antes de criar uma nova cópia assinada em
`dist/`, mas nunca executa ADB. O instalador MuMu continua responsável apenas
por instalar uma build já concluída e escolhida pelo usuário.

Rotas do gerador funcional:

| Método | Rota | Função |
| --- | --- | --- |
| `GET` | `/api/state` | bases disponíveis, sugestão de versão, execução e log |
| `POST` | `/api/validate` | revalida hash, modo, dependências, flags e saída |
| `POST` | `/api/build` | exige confirmação e inicia a build assíncrona |
| `POST` | `/api/open-dist` | abre exclusivamente a pasta `dist/` configurada |

O laboratório [`MuMu-Installer-UI-Lab`](../lab/MuMu-Installer-UI-Lab/) permanece
como referência visual isolada. O frontend aprovado foi copiado para
[`mumu_installer/web`](../mumu-installer/mumu_installer/web/) e ligado a uma API
HTTP local. O backend preserva ordenação por data, seleção da build mais nova,
estado independente das instâncias, progresso sequencial, instalação com
`-r -d` e validação de versão/data por `dumpsys package`. O laboratório continua
sem executar ADB nem instalar APKs.

Rotas do instalador funcional:

| Método | Rota | Função |
| --- | --- | --- |
| `GET` | `/api/state` | builds, dispositivos, progresso e log atual |
| `POST` | `/api/refresh` | relê `dist/` e consulta os dois seriais MuMu |
| `POST` | `/api/install` | valida confirmação/build e inicia a instalação assíncrona |

## 7. Modelo de autoridade

### 7.1 Autoridade de sala

O relay aceita exatamente dois participantes. A ordem de entrada define
`PLAYER_ONE` e `PLAYER_TWO`. Ele valida token, controla o ciclo de início e cria
o `MATCH_CONFIG` no modo coordenado.

A autoridade do papel acompanha a identidade do processo Android, não a porta
efêmera observada no pacote UDP. Uma mudança de porta por NAT migra perfil,
ACKs, configuração de luta e ações atrasadas para o endpoint substituto sem
retirar e reinserir o jogador na ordem da sala.

### 7.2 Autoridade de configuração

O relay escolhe:

- nível comum: menor nível anunciado pelos participantes, limitado a `1..52`;
- seed `uint64` não nula;
- arma, armadura, elmo e magia de cada papel; o modo validado continua usando
  `NoMagic` e o quarto slot só varia no modo expandido experimental;
- fingerprint derivado dos primeiros oito bytes de `SHA-256(payload)`.

Os clientes só marcam a configuração como pronta depois de aplicar o payload e
trocar `MATCH_CONFIG_ACK` com o fingerprint esperado.

### 7.3 Autoridade de controle e ação

- P1 publica o controle e as ações do lutador esquerdo;
- P2 publica o controle e as ações do lutador direito;
- o peer injeta somente o lado remoto;
- sequências repetidas ou antigas são ignoradas;
- ações importantes possuem confirmação e compensação de início atrasado;
- eventos reproduzidos remotamente não retornam ao protocolo.

### 7.4 Autoridade de combate

Cada cliente publica o estado do lutador que possui. HP e rounds são aplicados
ao lutador remoto. P1 resolve o terminal de timeout; KO e resultados usam época
e sequência para garantir aplicação única. A época avança na troca de round e
invalida estado do round anterior.

O snapshot de observação (`STATE`) não substitui o snapshot autoritativo
(`FIGHT_AUTHORITY`/`COMBAT_HP`). Misturar telemetria com escrita de estado foi
uma fonte histórica de regressões e deve ser evitado.

### 7.5 Autoridade espacial

Cada dono publica a posição do próprio lutador. A reconciliação atual corrige
somente o eixo X do modelo remoto após a simulação. Y e Z permanecem locais para
evitar personagens flutuando quando equipamentos possuem limites visuais
diferentes. Deltas não finitos, excessivos ou pertencentes a época antiga são
rejeitados.

### 7.6 Pacing

O pacing segura apenas o cliente adiantado. A troca de round mantém gerações de
relógio local e remoto; enquanto apenas um lado reiniciou o relógio, nenhuma
comparação entre rounds diferentes pode bloquear o `FixedUpdate`. Quando as
gerações coincidem, a limitação de deriva volta a valer.

## 8. Equipamento autoritativo

### 8.1 Modos

- `standard`: P1 e P2 usam Espada Ninja, Couro Simples e Sem Elmo;
- `random`: cada jogador recebe arma, armadura e elmo distintos, sorteados de
  forma reproduzível pela seed da partida;
- `expanded`: cada jogador recebe arma, armadura, elmo e magia distintos do
  catálogo experimental, com cobertura integral dos Atos I–III, sem alterar o
  pool `random` validado;
- `reroll`: troca a seed antes da luta e retransmite a configuração.

A interface web do relay abre em `expanded` por padrão, com um sorteio já visível
nos cartões de P1/P2 e `SORTEAR NOVAMENTE` habilitado. O operador pode voltar a
`random` ou `standard` antes da luta; a escolha permanece bloqueada durante a
partida.

### 8.2 Catálogo seguro inicial

O pool validado em `equipment.py` inclui oito armas, seis armaduras e seis
opções de elmo. O modo expandido contém as 83 peças de loja dos Atos I–III
(30 armas, 27 armaduras e 26 elmos), preserva 11 candidatos anteriores fora
desse recorte e oferece 7 magias. Ranged, corpos, esqueletos especiais e
equipamentos de chefes continuam fora.

O inventário versionado está em
[`equipment-inventory.json`](../lan-multiplayer/lan_bridge/data/equipment-inventory.json)
e é reproduzível pelo script
[`build-equipment-inventory.py`](../lan-multiplayer/scripts/build-equipment-inventory.py).
Ele combina o save `titan-complete`, a allowlist LAN atual e um snapshot
reproduzível da Shadow Fight Wiki em
[`equipment-wiki-catalog.json`](../lan-multiplayer/lan_bridge/data/equipment-wiki-catalog.json).
O inventário contém 755 entradas: 234 armas, 182 armaduras, 183 elmos, 93 armas
de longo alcance e 63 magias. Há 615 IDs confirmados por fontes internas do
repositório e 140 candidatos adicionais derivados do nome de arquivos de imagem
da wiki. Desses, 20 estão aprovados no sorteio validado, 86 foram habilitados
como experimentais, 457 aguardam validação e 192 permanecem
bloqueados.

O snapshot preserva 580 nomes publicados nas cinco páginas da wiki. Para 413
deles, o arquivo de imagem fornece um candidato a ID; 273 coincidem com IDs já
conhecidos e 140 ainda precisam ser verificados na build. Os outros 167 nomes
continuam em `unmappedWikiEntries`, sem inventar um ID quando a página não
oferece evidência suficiente.

A Definitive Edition inclui o conteúdo da Special Edition. Portanto, qualquer
entrada marcada pela wiki como `SE` ou `Special Edition` pertence explicitamente
ao escopo do inventário e recebe `definitiveEditionScope: included`. A marca
`Nintendo Switch only` não é promovida pela mesma regra: quando não há também a
marca SE, fica `out-of-scope-unless-runtime-confirmed`. Esses itens permanecem
no JSON apenas como referência e não entram na fila normal de validação. Só
podem ser promovidos se o ID e o recurso forem encontrados na build Android
usada pelo projeto.

Inventário completo e allowlist aleatória são conceitos separados: um item
pode estar documentado sem ser liberado para sorteio. A entrada na allowlist
exige validação manual nas duas perspectivas, durante troca de round e em uma
segunda luta consecutiva. As magias e os equipamentos dos Atos I–III ainda não
validados podem ser sorteados somente no modo `expanded`. Armas de longo alcance,
corpos/esqueletos especiais e equipamentos de chefes continuam bloqueados.
Equipamentos super entram no pool experimental, mas seus efeitos de encantamento
continuam proibidos e o vazamento tardio já observado permanece dívida crítica.
Os níveis e tipos de aquisição
observados no JSON descrevem o save de origem e não são tratados como atributos
intrínsecos de balanceamento. Da mesma forma, a presença na wiki confirma que o
item é documentado no jogo, mas um ID inferido do arquivo de imagem só pode ser
promovido depois de existir no runtime da build e materializar corretamente nas
duas telas. Quatro exceções necessárias para fechar os Atos I–III ainda não
aparecem no save de referência e recebem `runtime-presence-unconfirmed`:
`WEAPON_HW16_SCYTHE`, `WEAPON_HW16_SICKLES`, `WEAPON_SUPER_DADAO` e
`ARMOR_VAL17_MANTLE`.

### 8.3 Catálogo de encantamentos

Os encantamentos possuem inventário próprio em
[`enchantment-catalog.json`](../lan-multiplayer/lan_bridge/data/enchantment-catalog.json),
reproduzido por
[`sync-enchantments-wiki.py`](../lan-multiplayer/scripts/sync-enchantments-wiki.py).
A página atual da wiki produziu 37 entradas: 8 receitas simples, 9 médias, 12
míticas, 1 efeito exclusivo de desafio e 7 efeitos não obtíveis ou não usados.
O snapshot também preserva 50 IDs internos de perks observados no save para
mapeamento posterior; eles não são tratados automaticamente como equivalentes
aos nomes públicos.

O sincronizador de equipamentos associa por nome os encantamentos declarados em
cada linha da wiki. Foram encontradas 432 peças com pelo menos um encantamento,
incluindo 36 referências a Frenesi. Todos os 37 encantamentos permanecem
`blocked` para LAN. A futura ativação exige protocolo determinístico para
disparo, duração, stacks e efeitos sobre HP/posição, além de isolamento do save.

### 8.4 Materialização nativa

O ID correto no protocolo não basta. O jogo reconstrói perfis em diferentes
fases (`ViewerInit`, `CreateVS`, fábrica `RANDOM_EQUIPMENT`, `Fighter.ctor` e
aplicação de config). O hook atual:

1. clona o perfil em objeto gerenciado transitório;
2. separa as listas mutáveis de recursos e perks;
3. aplica arma, armadura, elmo e magia do snapshot mundial;
4. força `NoRanged`, usa `NoMagic` nos modos validados e mantém as listas de
   perks vazias;
5. reaplica o loadout no último ponto anterior à cópia física do Fighter;
6. nunca limpa nem modifica as listas do perfil persistente do save.

Essa guarda final foi necessária porque P1 era reconstruído a partir do save
depois de os dois processos já terem concordado sobre os mesmos IDs.

## 9. Protocolo de rede

### 9.1 Transporte e segurança

- UDP;
- porta padrão `24190`;
- envelope binário big-endian;
- payload máximo de 1024 bytes;
- sessão identificada pelos primeiros 16 bytes de `SHA-256(token)`;
- código de sala padrão `SF2L`, sempre quatro caracteres alfanuméricos;
- sem criptografia, confidencialidade ou autenticação forte.

O token separa salas e rejeita datagramas de outra sessão, mas o protocolo deve
ser usado apenas em LAN confiável.

### 9.2 Cabeçalho v1

| Campo | Tamanho | Conteúdo |
| --- | ---: | --- |
| Magic | 4 | `SF2L` |
| Version | 1 | `1` |
| Type | 1 | tipo do pacote |
| Payload length | 2 | tamanho validado |
| Sequence | 4 | contador `uint32` |
| Timestamp | 8 | Unix em milissegundos |
| Session | 16 | digest truncado do token |

### 9.3 Tipos de pacote

| ID | Tipo | Semântica |
| ---: | --- | --- |
| 1–4 | `HELLO`, `WELCOME`, `PING`, `PONG` | sessão e heartbeat |
| 5–6 | `INPUT`, `DISCONNECT` | controle e encerramento de transporte |
| 7–8 | `PROFILE`, `READY` | perfil transitório e confirmação |
| 9–11 | `FIGHT_READY`, `START`, `START_ACK` | barreira e início agendado |
| 12–15 | `STATE`, `PLAYER_ROLE`, `FIGHT_CONFIG`, `FIGHT_AUTHORITY` | telemetria, papel, identidade e autoridade |
| 16–17 | `MATCH_CONFIG`, `MATCH_CONFIG_ACK` | nível/loadouts e fingerprint |
| 18–19 | `ACTION`, `ACTION_ACK` | ação ordenada e confirmação |
| 20 | `COMBAT_HP` | HP/terminal versionado |
| 21–22 | `HIT_NOTICE`, `HIT_NOTICE_ACK` | evento cosmético confiável |
| 23–24 | `ARENA_OPEN`, `ARENA_OPEN_ACK` | abertura idempotente da arena |
| 25–26 | `PAUSE_STATE`, `PAUSE_ACK` | pausa por round/geração |

O payload de `HELLO` usa UTF-8 no formato `modelo|ANDROID_ID`. A parte anterior
ao primeiro `|` é somente apresentação; o payload completo é a identidade de
transporte usada para reconhecer a mesma instância depois de uma remapeação de
porta UDP. O envelope e a versão geral do protocolo permanecem inalterados.

### 9.4 Frequências e retransmissão

- input: aproximadamente 30 Hz (`33 ms`);
- estado observado: 20 Hz (`50 ms`);
- profile/config/fight-ready: retransmissão a cada `1000 ms`;
- start, arena-open e pause: retransmissão a cada `250 ms` até confirmação;
- delay padrão de início: `2000 ms`, aceitando `500..10000 ms`.

Pacotes de alta frequência podem ser descartáveis. Transições de sessão,
configuração, ação, pausa, evento terminal e abertura exigem confirmação ou
estado convergente.

## 10. Fluxo de uma partida

1. O operador abre `INICIAR-RELAY-LAN.bat`; HTTP e UDP são iniciados.
2. O relay define código, porta, modo de equipamento e seed.
3. Cada Android abre o lobby e envia `HELLO(modelo|ANDROID_ID)`; se a NAT trocar
   a porta, o relay migra o endpoint sem trocar o papel.
4. O relay atribui P1/P2 e responde `WELCOME` + `PLAYER_ROLE`.
5. Os clientes trocam `PROFILE`/`READY`.
6. O relay cria e envia `MATCH_CONFIG`; ambos aplicam e confirmam o fingerprint.
7. P1 solicita a arena com `ARENA_OPEN`; P2 confirma.
8. A thread Unity cria contexto e perfis transitórios, abre `ModuleFight` e
   prepara os Fighters.
9. Cada cliente envia `FIGHT_CONFIG` e `FIGHT_READY`.
10. O relay verifica compatibilidade e envia o mesmo `START` agendado.
11. Ambos respondem `START_ACK`; a simulação é liberada.
12. Durante a luta, input, ações, posição, HP, rounds e eventos são trocados por
    canais distintos.
13. Pausa e retomada usam geração/ACK; um terminal usa época/seq e é aplicado uma
    única vez.
14. O settlement LAN retorna recompensas zero e bloqueia os contadores já
    auditados.
15. Os processos retornam ao lobby, desarmam os hooks LAN e podem iniciar uma
    nova sessão.

## 11. Ciclo de vida e falhas

### 11.1 Pausa

Concluída na p190. Qualquer jogador pode solicitar pausa. Os dois processos
congelam simulação, relógio, entrada e ações. Retomada usa a mesma máquina de
estado e não pode ocorrer unilateralmente.

### 11.2 Saída voluntária

Concluída na p193. O desistente recebe derrota, o peer recebe vitória por W.O. e
o terminal é idempotente. A intenção terminal deve ocorrer antes da limpeza da
sessão.

### 11.3 Perda abrupta

Ainda pendente. `DISCONNECT`, timeout, processo morto e perda de rede precisam
passar por uma janela curta de graça e convergir para o mesmo terminal de W.O.
Hoje não se deve declarar esse cenário como resolvido.

### 11.4 Reutilização

Todo teardown deve limpar entrada, pausa, sequências, confirmações, época,
perfis transitórios, configuração e caches da arena anterior. O relay reinicia o
ciclo quando recebe um novo pedido válido de arena, sem apagar estado em uma
retransmissão do mesmo pedido.

Uma troca isolada da porta UDP de origem não é teardown. Quando o `HELLO`
identifica a mesma instância, o relay deve migrar o endpoint e conservar papel,
perfil e handshakes; somente `DISCONNECT` ou timeout real removem o participante.

## 12. Isolamento de save e campanha

### 12.1 Regra

Nenhum caminho LAN pode modificar dinheiro, bônus, cooldown, equipamento
persistente, progresso, estatística ou conquista. A partida deve ser descartável.

### 12.2 Mecanismos atuais

- luta aberta por contexto transitório, não pelo botão do Duelo;
- settlement substituído por resultado temporário com recompensas zero;
- perfis, listas de recursos e perks clonados;
- loadout aplicado apenas aos clones/Fighters da arena;
- escrita de `XmlAttribute.CurrentValue` bloqueada durante a arena LAN;
- desarme ao retornar ao mapa/dojo;
- comparador semântico de saves antes/depois.

### 12.3 Auditoria histórica

O p182 provou que somente mudar o modo de luta não isola persistência: dinheiro,
bônus e contadores foram alterados. O p183 zerou recompensas, mas ainda modificou
`LongRounds`, `PerfectRound` e `TournamentsBeaten`. Os experimentos p204/p205
interceptaram escritores incorretos. O p206 localizou `XmlAttribute.set_Value`;
o p207 tornou esse isolamento testável ao corrigir o stall de round; o resultado
confirmou os três contadores bloqueados.

O isolamento continua incompleto porque a conquista `CUIDADOSO` ainda foi
concedida. O próximo trabalho deve localizar o pipeline de achievements, sem
ampliar o bloqueio de XML de maneira global e arriscada.

## 13. Build e empacotamento

### 13.1 Build completa

[`build-lan-transport-apk.ps1`](../lan-multiplayer/scripts/build-lan-transport-apk.ps1):

1. valida o SHA-256 do APK original;
2. decodifica uma cópia com apktool;
3. compila Java 8 e converte com D8;
4. compila `libsf2lanhook.so` com NDK/Clang para Android API 24 ARM64;
5. injeta provider, permissões, dex, fonte e biblioteca nativa;
6. recompõe, alinha, assina e verifica o APK;
7. remove intermediários;
8. nunca usa o APK original como destino.

APK original aceito:

- caminho padrão: `game/Shadow Fight 2 DE/Shadow Fight 2_ DE.apk`;
- SHA-256: `09A5F4906FDE71BA734AB2282D5498C4D03DF9059D6355CA1E4B94CA8C570CCA`.

### 13.2 Repack incremental

[`repack-lan-native.ps1`](../lan-multiplayer/scripts/repack-lan-native.ps1)
substitui a biblioteca nativa em uma base verificada e, opcionalmente, recompila
a bridge. Ele recusa sobrescrita de output, workspace inseguro e bases não
permitidas para `-RebuildBridge`.

Flags de diagnóstico não podem entrar silenciosamente em uma build estável.
Cada APK deve registrar base, commit, flags, SHA-256 e resultado dos testes.

### 13.3 Assinatura e instalação

- alinhamento por `zipalign`;
- assinatura de desenvolvimento por `apksigner`, com v2/v3 verificados;
- instalação MuMu por `adb install -r`, preservando dados;
- serials autorizados pela ferramenta: `emulator-5554` e `emulator-5556`;
- dispositivo físico nunca deve ser escolhido automaticamente.

### 13.4 Gerador web local

[`build-generator`](../build-generator/) é a camada de orquestração manual sobre
os dois scripts anteriores. `GERAR-BUILD-LAN.bat` inicia o servidor de biblioteca
padrão em loopback e abre o frontend HTML/CSS/JavaScript. O backend aceita apenas
bases conhecidas: o APK original homologado para build completa ou um APK já
existente em `dist/` para repack. A reconstrução da bridge permanece limitada às
hashes explicitamente permitidas pelo script incremental.

O número do protótipo determina um nome novo e previsível em `dist/`. A operação
é recusada quando esse arquivo já existe. Cada execução usa um workspace único
em `build/build-generator/`, monta argumentos por allowlist e repassa as flags
experimentais de vida, translação e diagnóstico sem alterar os defaults
silenciosamente. A confirmação da interface é revalidada no backend imediatamente
antes de iniciar o processo.

## 14. Testes e gates de qualidade

### 14.1 Testes automatizados

Executar a partir de `lan-multiplayer`:

```powershell
python -m unittest discover -s tests -v
```

A suíte cobre protocolo, relay, API web, lobby, fontes nativas, pacing, épocas,
terminal, mensagens de golpe e auditorias de ação/combate. O p217 registrou 106
testes Python. Testes C dos headers nativos ficam em `tests/native` e devem ser
executados no pipeline que compila o hook.

O `mumu-installer` possui uma suíte própria com ADB simulado. Ela valida a
ordenação das builds, confirmação explícita, recusa quando uma instância está
ausente e os dois comandos `install -r -d` restritos a `emulator-5554` e
`emulator-5556`. Em 2026-12-02, os quatro testes passaram junto da validação
sintática do JavaScript e de uma prévia HTTP local com builds e dispositivos
reais; nenhuma instalação real foi iniciada nesse ensaio.

O `build-generator` possui uma suíte própria sem invocar a toolchain real. Ela
valida seleção da base, numeração, hashes permitidas, preservação das flags,
confirmação explícita, saída nova e ausência de qualquer comando ADB. Em
2026-12-03, os sete testes passaram junto das verificações sintáticas de Python,
JavaScript e PowerShell; nenhuma build ou instalação real foi iniciada.

Depois desse gate, a execução funcional completa gerou a candidata p218 com o
catálogo expandido dos Atos I-III. O APK de `1.123.258.245` bytes recebeu o
SHA-256 `1291BC1471C4099A6EB28E6EFCDAF7D6BEE84F14AAD6CC251E4B28F1AED8CFFC`
e passou na verificação de assinatura v2/v3. O gerador não realizou instalação;
materialização, movesets, magia e sincronização permanecem sujeitos ao ensaio
manual nas duas instâncias.

O primeiro ensaio de conexão com o relay em modo `expanded` revelou uma regressão
determinística na p218: P1 e P2 entravam, recebiam o mesmo `MATCH_CONFIG` v3 e
abandonavam o transporte; o relay expirava os dois slots 15 segundos depois. Os
arquivos `sf2lan-status.json` das duas instâncias registraram
`ArrayIndexOutOfBoundsException: length=6; index=6`. O decodificador Android lia
oito tamanhos, mas havia preservado um vetor de apenas seis campos da versão
anterior. A fonte passou a derivar os dois vetores de `ITEM_FIELD_COUNT = 8` e
ganhou teste de regressão. A correção ainda exige nova APK e gate manual; a p218
não deve ser considerada apta para salas no protocolo v3.

Um segundo ensaio da p218, depois de reiniciar o relay corrigido, reproduziu a
mesma queda. O snapshot HTTP mostrou novos `HELLO`, portas efêmeras e timeout,
mas `sf2lan-status.json` e `adb logcat` nas duas VMs provaram que esses endpoints
eram consequência do transporte reiniciar após o mesmo
`ArrayIndexOutOfBoundsException: length=6; index=6`. Portanto, a p218 instalada
ainda contém o decodificador de seis campos; não era uma bridge v3 corrigida.
No commit `abbd10e`, seis campos eram corretos porque relay e APK ainda usavam
juntos o payload v2. A fonte atual usa oito campos de forma consistente, mas
precisa ser empacotada em uma nova APK antes de qualquer novo gate de conexão.

A migração de endpoint pela identidade `modelo|ANDROID_ID` permanece como
hardening independente para mudanças reais da NAT. Em 03/12/2026, os 129 testes
Python passaram, incluindo regressões para identidade estruturada e modelo
legado que trocam a porta de P1 sem inverter P1/P2. Esses testes não tornam a
p218 binariamente compatível com `MATCH_CONFIG` v3.

A candidata p219 foi gerada em 03/12/2026 pelo build-generator em modo completo,
com Java e ARM64 atuais e flags de autoridade de vida e translação preservadas.
SHA-256: `505B2E2FB8B0B0C539EEF926405B77D130EBCD9C798CED301141ECF10C135B61`.
A assinatura v2/v3 passou; um teste executado em Java validou round-trip dos
oito campos, fingerprint, magia de P2 e rejeição de pacote truncado. A inspeção
do `classes8.dex` extraído da APK final confirmou arrays de oito posições no
decodificador. A p219 ainda não foi instalada nem validada em gameplay: o
usuário fará a instalação e o próximo gate é a conexão bilateral e liberação
do início da luta. Detalhes em `EQUIPMENT-EXPANSION-EXPERIMENTAL.md`.

### 14.2 Teste manual mínimo de combate

1. conectar P1/P2 e conferir papel, código e loadout no relay;
2. validar visualmente o mesmo P1 e P2 nas duas telas;
3. movimentar e atacar nos dois sentidos;
4. provocar dano, crítico e troca de lado;
5. encerrar um round com ambos feridos;
6. confirmar vida real e barras cheias no round seguinte;
7. completar luta por KO ou timeout;
8. verificar Win/Lose correto e recompensas zero;
9. voltar ao lobby e iniciar outra luta sem reiniciar jogo/relay;
10. comparar saves antes/depois.

Automação de ataque deve ser lenta e limitada: no máximo três golpes, espaçados
por cerca de `1,5 s`. O pulso antigo de `220 ms` agravava divergências e impedia
intervenção manual.

### 14.3 Matriz de regressão obrigatória

- P1 e P2 com saves/equipamentos persistentes diferentes;
- equipamento padrão e aleatório;
- pelo menos dois tipos de arma com movesets distintos;
- pausa iniciada por cada papel;
- saída voluntária iniciada por cada papel;
- dois rounds e duas partidas consecutivas;
- perda de pacote/reordenação para eventos confiáveis;
- retorno ao Duelo original com sessão LAN desarmada;
- save com encantamento/Frenesi e conjunto especial para provar isolamento.

### 14.4 Observabilidade

- interface web: participantes, atividade, configuração e eventos importantes;
- `sf2lan-status.json`: estado local/remoto, papel, handshakes e comparação;
- `adb logcat` com tag `SF2LAN`: instalação de hooks, perfis, loadouts, épocas,
  terminal, pacing e erros JNI;
- evidências versionadas apenas quando não contêm conteúdo proprietário;
- logs completos de ensaio podem ficar em `build/` e são artefatos locais.

## 15. Segurança e preservação

- relay HTTP escuta apenas loopback por padrão;
- relay UDP deve ser exposto somente em rede privada confiável;
- provider Android não é exportado;
- tamanho, versão, sessão e payload de todo pacote são validados;
- filas diagnósticas têm limite para evitar crescimento indefinido;
- nenhuma chave forte ou dado pessoal é transportado;
- APK, save, backups, builds e dumps permanecem ignorados pelo Git;
- comandos destrutivos nunca usam raiz do repositório como diretório temporário;
- toda build ocorre em cópia e verifica que a base não mudou.

## 16. Estrutura do repositório

```text
assets/                    fontes e recursos próprios do projeto
docs/                      documentação transversal e este TDD
lab/
  LAN-Build-UI-Lab/        laboratório visual do gerador manual de builds
  LAN-UI-Lab/              laboratório visual do lobby Android
  MuMu-Installer-UI-Lab/   laboratório visual do instalador de builds
  Relay-UI-Lab/            laboratório visual do relay web
  Save-Manager-UI-Lab/     referência visual da interface web do Save Manager
lan-multiplayer/
  lan_bridge/              protocolo, relay, web e bridge Android/nativa
  scripts/                 build, repack, auditoria, comparação e limpeza
  tests/                   testes Python, fonte e componentes nativos
  docs/                    diário técnico, evidências e checkpoints
mumu-installer/            instalador gráfico de APKs em duas instâncias
build-generator/           gerador web local de novas builds, sem instalação
save-manager/              editor/backup web local de saves e backend ADB
game/                      APK original local, não versionado
dist/                      APKs gerados, não versionados
build/ e tmp/              intermediários e evidências locais descartáveis
backups/                   snapshots locais, não versionados
```

## 17. Decisões arquiteturais consolidadas

| Decisão | Motivo | Consequência |
| --- | --- | --- |
| Dois clientes simulam a luta | não existe servidor com runtime do jogo | requer autoridade dividida e reconciliação explícita |
| Relay é autoridade de sala, não de física | mantém implementação simples e local | clientes ainda precisam convergir combate/posição |
| Papel acompanha identidade estável, não porta UDP | a NAT do MuMu pode remapear a porta durante a sessão | relay migra endpoint e estado sem reordenar P1/P2 |
| P1/P2 são papéis mundiais fixos | elimina espelhamento ambíguo | toda comparação usa esquerda/direita canônica |
| Eventos usam canais separados | evita dano duplicado por evento cosmético | protocolo possui tipos e ACKs específicos |
| Arena LAN é transitória | protege Duelo e campanha | exige preparação IL2CPP própria e teardown completo |
| Perfis são clones gerenciados | save local difere entre aparelhos | requer listas independentes e barreiras de escrita |
| Reconciliação espacial só em X | Y/Z variam com bounds do equipamento | evita flutuação; não resolve toda física remota |
| Relay web usa biblioteca padrão | implantação local de uma etapa | HTTP simples, sem framework ou autenticação |
| Save Manager web replica o laboratório aprovado | separar prototipação visual de operações sensíveis | frontend funcional usa API HTTP exclusivamente local; geração, validação e ADB permanecem no backend Python testado |
| Instalador MuMu web replica o laboratório aprovado | manter seleção e progresso claros sem duplicar a lógica ADB | API HTTP somente local; backend limita destinos aos dois seriais e executa instalação assíncrona confirmada |
| Gerador de build web replica o laboratório aprovado | permitir que o operador gere APKs sem depender de uma IA | API HTTP somente local; valida e orquestra scripts existentes, cria saída nova e nunca executa ADB |
| Interfaces funcionais preservam as convenções visuais dos laboratórios | reduzir divergência entre protótipo aprovado e ferramenta usada nos testes | ajustes de identidade, hierarquia, mensagens e responsividade devem ser replicados no lab correspondente |
| Catálogo de item é allowlist | IDs arbitrários podem quebrar modelo/moveset | expansão exige validação item a item |
| Protocolo permanece v1 com payloads versionados | compatibilidade durante prototipação | mudanças incompatíveis devem criar nova versão explícita |

## 18. Evolução histórica por marcos

Esta tabela resume commits que mudaram o design, não cada ajuste visual.

| Commit | Marco |
| --- | --- |
| `23e1a2e` | início do gerenciador de saves |
| `b195da4` | primeiro protótipo LAN |
| `a8e9290`–`8e8c400` | transporte validado e controle remoto de P2 |
| `f4b5cad` / `b785498` | overlay diagnóstico e captura dos controles nativos |
| `28268cc` / `bbc26b7` | negociação de perfis e relay |
| `a42e249` / `fc8ff9a` | lutadores canônicos e supressão completa de IA |
| `0ab57d2`–`02c9f5c` | controles e início sincronizado estabilizados |
| `57e06ae` / `77a710f` | autoridade dividida e equipamento canônico |
| `b56adf7`–`5093882` | ações ordenadas, fase e compensação de atraso |
| `80da9de`–`eec1e99` | posição, HP experimental e pacing de round |
| `ae19057`–`3d33c4a` | timeout, terminal e apresentação de resultado |
| `aa1e693`–`0c81b04` | lobby, abertura coordenada e ciclo de arena |
| `b7e4594` | mensagens de golpe sincronizadas |
| `a29ac6d` / `cbc70ad` | pausa e desistência/W.O. voluntário |
| `dc7d446` | lobby Android redesenhado a partir do laboratório |
| `5c6f138` | preservação do estado durante desconexão |
| `1f31dff` | isolamento de save e pacing por geração |
| `4cc413e` / `8b91d38` | autoridade espacial, HUD e checkpoint integrado |
| `eeb5eae` | relay migrado de Tkinter para web |
| `b7e5e10` | loadouts autoritativos padrão/aleatório |
| `e58eb5b` | isolamento final dos loadouts e controles da arena |
| `24c0bb7` | reset visual da vida por época entre rounds |

## 19. Riscos técnicos

| Risco | Sinal | Mitigação atual/próxima |
| --- | --- | --- |
| dependência de RVAs fixos | crash ou hook ausente após trocar APK | hash obrigatório e versão única suportada |
| estado do save vazar tardiamente | item, perk, Frenesi ou conquista | clones, allowlist, auditoria e instrumentação do primeiro escritor |
| simulações divergirem em reação física | distância diferente após crítico | autoridade por dono e reconciliação X; investigar impulso/velocidade |
| round misturar gerações | freeze até relógio remoto alcançar valor antigo | geração de pacing local/remota |
| bridge e `.so` ficarem incompatíveis | `UnsatisfiedLinkError` em loop | rebuild conjunto e testes de símbolos JNI |
| NAT do MuMu trocar a porta UDP | um jogador derruba o outro, `sala cheia` e papéis instáveis | identidade `modelo|ANDROID_ID` e migração atômica do endpoint preservando a ordem |
| evento confiável aplicar duas vezes | resultado/round duplicado | época, sequência, ACK e idempotência |
| relay encerrar durante luta | terminal ausente | implementar W.O. por timeout de transporte |
| catálogo conter item incompatível | pose/moveset/modelo incorreto | allowlist e gate manual por item |
| README ficar atrás do protótipo | decisões erradas na retomada | este TDD com commit-base explícito |

## 20. Próximas etapas recomendadas

Ordem que preserva o checkpoint atual:

1. investigar a recorrência da HUD reduzida na instância 2 após troca de round,
   relatada depois da p219, e executar a triagem arma por arma da sincronização
   espacial; em seguida implementar o seletor de atos conforme o
   [plano de validação por ato](../lan-multiplayer/docs/ACT-EQUIPMENT-VALIDATION-PLAN.md);
2. localizar e bloquear somente o caminho de concessão de conquistas na arena LAN;
3. localizar a fonte tardia dos efeitos de encantamento, usando Frenesi da arma
   e Shielding da armadura como casos já reproduzidos na p217, sem modificar o
   perfil persistente;
4. implementar perda abrupta → janela de graça → W.O. idempotente;
5. repetir auditoria completa de save e duas partidas consecutivas;
6. validar atributos/nível dos equipamentos aleatórios;
7. verificar os 140 candidatos derivados da wiki contra os recursos da build,
   mapear os 167 nomes ainda sem ID e enriquecer o inventário com tier e
   compatibilidade de modelo/moveset;
8. ampliar a allowlist segura item a item e somente depois expandir para
   equipamento personalizável.

Os diagramas versionados de fluxo da tarefa e arquitetura já estão disponíveis
em Mermaid e SVG na pasta [`docs/diagrama`](diagrama/README.md).

## 21. Documentos de referência

- [Plano de validação de armas e seletor de Atos I–VII](../lan-multiplayer/docs/ACT-EQUIPMENT-VALIDATION-PLAN.md)

- [Plano de evolução para multiplayer pela internet](INTERNET-MULTIPLAYER-PLAN.md)
- [Diagrama de arquitetura — fonte Mermaid](diagrama/arquitetura.mmd)
- [Diagrama de arquitetura — SVG](diagrama/arquitetura.svg)
- [Fluxo da partida — fonte Mermaid](diagrama/fluxo-tarefa.mmd)
- [Fluxo da partida — SVG](diagrama/fluxo-tarefa.svg)
- [Desenvolvimento do modo LAN](../lan-multiplayer/docs/LAN-MODE-DEVELOPMENT.md)
- [Protocolo SF2 LAN](../lan-multiplayer/docs/LAN-PROTOCOL.md)
- [Expansão experimental de equipamento e magia](../lan-multiplayer/docs/EQUIPMENT-EXPANSION-EXPERIMENTAL.md)
- [Separação entre Duelo e lobby LAN](../lan-multiplayer/docs/DUEL-LAN-SEPARATION.md)
- [Playbook de conclusão](../lan-multiplayer/docs/MULTIPLAYER-COMPLETION-PLAYBOOK.md)
- [Dívida do ciclo de vida](../lan-multiplayer/docs/SESSION-LIFECYCLE-TECHNICAL-DEBT.md)
- [Sincronização de pausa](../lan-multiplayer/docs/PAUSE-SYNC-P190.md)
- [Desistência e W.O.](../lan-multiplayer/docs/FORFEIT-SYNC-P193.md)
- [Equipamento canônico](../lan-multiplayer/docs/EQUIPMENT-CANONICALIZATION-P146.md)
- [Ciclo de rounds](../lan-multiplayer/docs/ROUND-LIFECYCLE-P154.md)
- [Época de combate](../lan-multiplayer/docs/COMBAT-EPOCH-P155.md)
- [Terminal autoritativo](../lan-multiplayer/docs/AUTHORITATIVE-TERMINAL-P158.md)
- [Entrega de terminais](../lan-multiplayer/docs/TERMINAL-DELIVERY-P160.md)
- [Fluxo de resultado](../lan-multiplayer/docs/RESULT-FLOW-P161.md)
- [Mensagens de golpe](../lan-multiplayer/docs/HIT-NOTICE-SYNC-P169.md)

## 22. Regra de manutenção do TDD

Toda mudança estrutural deve acrescentar, no mesmo commit:

- novo comportamento e motivação;
- componente e contrato afetados;
- compatibilidade de protocolo/build;
- teste automatizado e gate manual necessário;
- risco, rollback e dívida criada;
- novo commit-base no cabeçalho quando o marco for aprovado.

O TDD descreve somente o que existe ou foi explicitamente decidido. Hipóteses de
engenharia reversa devem permanecer identificadas como hipótese até haver log,
disassembly, teste automatizado ou validação manual que as confirme.

### 22.1 Atualização obrigatória depois de testes

Todo teste automatizado ou manual que produza aprendizado novo deve gerar uma
atualização documental antes de o trabalho ser considerado encerrado. Isso inclui
testes aprovados, reprovados, inconclusivos e regressões.

O registro deve informar, quando aplicável:

- data, ambiente, commit, protótipo, APK e SHA-256;
- flags de build, configuração de relay e papéis usados;
- cenário, resultado esperado e resultado observado;
- logs, capturas ou outros artefatos que sustentam a conclusão;
- decisão confirmada ou hipótese descartada;
- regressões, limitações e próximo gate manual;
- impacto no estado funcional, riscos e pendências deste TDD.

Além deste arquivo, o documento específico em `lan-multiplayer/docs` deve receber
os detalhes do ensaio. Os diagramas devem ser atualizados se o teste provocar uma
mudança de arquitetura, fluxo, autoridade ou ciclo de vida. A política completa e
o modelo de registro ficam em [`docs/README.md`](README.md).

Passar em compilação ou testes unitários não autoriza declarar uma candidata como
checkpoint funcional quando ainda existir um gate manual pendente.
