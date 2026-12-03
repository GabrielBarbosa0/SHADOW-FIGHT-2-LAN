# Shadow Fight 2: Definitive Edition — LAN Multiplayer

![Banner do Shadow Fight 2 LAN](assets/marketing/shadow-fight-lan.png)

Projeto comunitário e experimental para adicionar multiplayer local via LAN ao
APK Android ARM64 de **Shadow Fight 2: Definitive Edition 2.41.9**.

O objetivo é permitir que duas pessoas disputem uma luta usando dois aparelhos
ou duas instâncias Android conectadas à mesma rede. O projeto trabalha
exclusivamente sobre a Definitive Edition; outros ports e recompilações são
apenas referências de pesquisa e não são usados como base do jogo.

> Este repositório não contém nem distribui o APK de Shadow Fight 2. Para gerar
> uma build é necessário possuir localmente uma cópia compatível do jogo.

## Estado atual

O protótipo p170 foi testado em duas instâncias independentes do MuMu Player e
já oferece:

- interface no próprio jogo para criar, entrar e sair de uma sala LAN;
- negociação de sessão e início coordenado da luta;
- P1 controlando o lutador esquerdo e P2 controlando o lutador direito;
- reprodução dos dois controles nas duas telas;
- IA dos lutadores desativada durante a sessão LAN;
- posição, direção, ações e animações sincronizadas;
- perfil canônico temporário nos quatro avatares: Shadow, Espada Ninja,
  armadura e capacete básicos, sem magia, arma de longo alcance ou encantamentos;
- dano e vida sincronizados por autoridade dividida entre P1 e P2;
- rounds, nocaute, vitória, derrota e telas finais sincronizados;
- marcador amarelo indicando o lutador local correto em cada aparelho;
- mensagens de combate `CRITICAL`, `HEAD HIT`, `COMBO` e `SHOCK`
  transportadas pelo protocolo LAN.

O APK continua sendo um protótipo de pesquisa. A conexão e o combate foram
validados principalmente em duas VMs MuMu no mesmo computador. A interface de
sala ainda não substitui todo o fluxo nativo do modo Duelo: abrir uma arena
independente diretamente pelo lobby, revanche completa e abandono seguro de
uma luta continuam em desenvolvimento. O evento `SHOCK` já possui suporte no
protocolo, mas ainda precisa de uma ocorrência natural para validação visual.

## Como funciona

O módulo combina quatro camadas:

1. hooks ARM64 no IL2CPP da Definitive Edition;
2. uma ponte Android/Java injetada no APK;
3. transporte UDP confiável para sessão, controles e eventos importantes;
4. autoridade dividida: cada jogador publica o estado do próprio lutador.

Eventos cosméticos, ações, posição e combate usam canais separados. Isso evita
que uma mensagem como `CRITICAL` aplique dano novamente ou que a reprodução de
um evento remoto seja reenviada em loop.

Detalhes técnicos:

- [política e índice da documentação](docs/README.md);
- [documento de design técnico](docs/TDD.md);
- [plano de evolução para multiplayer pela internet](docs/INTERNET-MULTIPLAYER-PLAN.md);
- [diagrama de arquitetura](docs/diagrama/arquitetura.svg);
- [fluxo completo de uma partida LAN](docs/diagrama/fluxo-tarefa.svg);
- [desenvolvimento do modo LAN](lan-multiplayer/docs/LAN-MODE-DEVELOPMENT.md);
- [protocolo de rede](lan-multiplayer/docs/LAN-PROTOCOL.md);
- [análise com REA](lan-multiplayer/docs/REA-DEFINITIVE-EDITION-ANALYSIS.md);
- [playbook e etapas restantes](lan-multiplayer/docs/MULTIPLAYER-COMPLETION-PLAYBOOK.md);
- [mensagens de golpe](lan-multiplayer/docs/HIT-NOTICE-SYNC-P169.md).

## Requisitos

- Windows e PowerShell;
- Java;
- Android SDK, Build Tools e ADB;
- Android NDK ARM64;
- Python 3 para relay e testes;
- APK local compatível da Definitive Edition.

## Relay LAN com interface gráfica

Para conectar dois celulares nesta versão alfa, execute
[`INICIAR-RELAY-LAN.bat`](INICIAR-RELAY-LAN.bat). O aplicativo inicia o relay sem
manter um CMD aberto e mostra o IP do computador, código da sala, porta UDP e o
estado dos jogadores P1 e P2. Os dois aparelhos devem estar na mesma rede Wi-Fi
e informar os mesmos dados exibidos na janela.

Antes de iniciar a luta, o relay permite alternar entre equipamento padrão,
aleatório validado e expandido experimental. O modo expandido sorteia arma,
armadura, elmo e magia para cada jogador e cobre todas as 83 peças de loja dos
Atos I–III. Ele deve ser validado visualmente nas duas perspectivas antes que
seus itens sejam promovidos ao conjunto estável.

## Laboratórios visuais

A pasta [`lab`](lab/README.md) contém protótipos independentes do APK. O
[`LAN UI Lab`](lab/LAN-UI-Lab/README.md) permite experimentar o botão flutuante,
pergaminho, campos, salas, estados e botões no navegador antes de portar uma
decisão aprovada para o Android. Abra `lab/LAN-UI-Lab/ABRIR-LAB.bat`; nenhuma
compilação ou instalação do jogo é necessária.

| Propriedade | APK de referência |
| --- | --- |
| Pacote | `com.sf2.de` |
| Versão | `2.41.9` (`versionCode 30000102`) |
| ABI | `arm64-v8a` |
| SHA-256 | `09A5F4906FDE71BA734AB2282D5498C4D03DF9059D6355CA1E4B94CA8C570CCA` |

O script recusa automaticamente um APK de origem com hash diferente.

## Gerar o APK LAN

Mantenha o APK original em:

```text
game/Shadow Fight 2 DE/Shadow Fight 2_ DE.apk
```

Na raiz do repositório, escolha nomes novos para a área temporária e a saída:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass `
  -File .\lan-multiplayer\scripts\build-lan-transport-apk.ps1 `
  -WorkingDirectory .\build\minha-build `
  -OutputApk .\dist\Shadow-Fight-2-Definitive-Edition-LAN.apk
```

O processo cria uma cópia modificada, assina o novo APK, verifica a assinatura
e remove os intermediários ao terminar. O APK e o save originais nunca são
usados como destino da build.

### Interface gráfica

Para validar o ambiente e gerar manualmente uma nova cópia pela interface web,
execute:

```text
build-generator\GERAR-BUILD-LAN.bat
```

O gerador abre em `http://127.0.0.1:8768/`, lista as bases disponíveis, preserva
as flags selecionadas e acompanha o script em tempo real. Ele não instala o APK;
use o `mumu-installer` separadamente depois de revisar a build criada.

## Testes

```powershell
Set-Location .\lan-multiplayer
python -m unittest discover -s tests -v
```

Confira sempre os destinos antes de qualquer teste Android:

```powershell
adb devices
```

As builds recentes foram instaladas apenas nas instâncias MuMu autorizadas. Um
telefone conectado por USB não deve ser usado sem autorização explícita.

## Limpeza de builds

Cada APK completo ocupa aproximadamente 1,05 GiB. Simule a limpeza com:

```powershell
.\lan-multiplayer\scripts\cleanup-lan-builds.ps1
```

Use `-Apply` somente depois de revisar a simulação. O script preserva o APK
original, backups e saves.

## Editor de saves

O editor de saves que deu origem ao repositório continua preservado em
[`save-manager/`](save-manager/README.md), mas agora é uma ferramenta auxiliar
e não o foco principal. Ele permite gerar perfis, criar backups e aplicar um
`users.xml` por ADB.

## Estrutura

- `lan-multiplayer/`: código principal, protocolo, hooks, scripts, testes e documentação;
- `build-generator/`: interface web local para validar e gerar uma nova build;
- `save-manager/`: editor e gerenciador auxiliar de saves;
- `game/`: APK e dados locais ignorados pelo Git;
- `dist/`: builds experimentais locais ignoradas pelo Git;
- `build/` e `tmp/`: intermediários descartáveis ignorados pelo Git.

## Segurança e preservação

- nunca substitua o APK original;
- nunca edite o `users.xml` original diretamente;
- mantenha backups antes de instalar builds experimentais;
- não publique APKs ou recursos proprietários do jogo;
- crie checkpoints Git somente depois de validar uma alteração.

## Licença

O código-fonte e a documentação são disponibilizados sob a
[MIT License](LICENSE). Shadow Fight 2 e seus elementos pertencem aos
respectivos titulares. Este é um projeto comunitário não oficial.
