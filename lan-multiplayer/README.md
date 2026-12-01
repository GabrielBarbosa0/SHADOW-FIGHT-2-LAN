# Módulo multiplayer LAN

Componente principal do projeto Shadow Fight 2: Definitive Edition — LAN
Multiplayer. Contém a ponte UDP, o código Android injetado, os hooks IL2CPP
ARM64, o relay, scripts de build e a documentação da engenharia reversa.

## Funcionalidades atuais

- lobby Android para criar, entrar e sair de uma sala;
- handshake de perfil, configuração, arena e início da luta;
- controles independentes de P1 e P2 reproduzidos nas duas instâncias;
- IA remota desativada;
- sincronização de posição, direção, ações e animações;
- configuração autoritativa de equipamento padrão ou aleatório por jogador;
- combate autoritativo com vida, dano, rounds, KO e resultado;
- telas finais de vitória e derrota;
- marcador visual do lutador local;
- sincronização de `CRITICAL`, `HEAD HIT`, `COMBO` e `SHOCK`.

## Limitações

O módulo ainda é experimental e foi validado principalmente em duas instâncias
MuMu. O lobby conecta os peers, mas ainda não substitui completamente o fluxo
do modo Duelo: abertura automática de arena independente, revanche e abandono
seguro durante uma luta continuam pendentes. A seleção aleatória de equipamento
já está integrada ao protocolo, mas ainda precisa de validação completa em duas
instâncias, especialmente para movimentos, atributos e transições de round.

Também estão registrados como dívida técnica: impedir o retorno de equipamento
e encantamentos do save após uma desconexão e converter encerramento abrupto ou
perda de rede em W.O. após uma janela de tolerância. Pausa/retomada e saída
voluntária com derrota por desistência já são sincronizadas. Consulte
[`docs/SESSION-LIFECYCLE-TECHNICAL-DEBT.md`](docs/SESSION-LIFECYCLE-TECHNICAL-DEBT.md).

## Estrutura

- `lan_bridge/`: protocolo Python e código Android/ARM64 injetado no APK;
- `scripts/`: build, repack incremental, análise e limpeza de APKs antigos;
- `tests/`: testes automatizados do protocolo, relay e componentes nativos;
- `docs/`: protocolo, checkpoints e resultados da engenharia reversa.

## Testes

Execute a partir da raiz do repositório:

```powershell
Set-Location .\lan-multiplayer
python -m unittest discover -s tests -v
```

## Iniciar o relay com interface web

No Windows, abra `INICIAR-RELAY-LAN.bat` na raiz do repositório. O iniciador
mantém um terminal pequeno para o servidor, abre `http://127.0.0.1:8765/` no
navegador e inicia automaticamente o relay UDP na porta `24190`. A página usa
diretamente o desenho aprovado em `lab/Relay-UI-Lab` e mostra:

- os endereços IP que podem ser usados pelos celulares;
- o código compartilhado da sala;
- P1 e P2, com nome, IP, porta e atividade;
- configuração da partida, início da luta e eventuais erros de conexão.

Os dois botões adicionais permitem alternar entre equipamento padrão e aleatório,
além de sortear novamente antes da luta. Os cartões de P1 e P2 mostram arma,
armadura e elmo escolhidos pelo relay. O sorteio é enviado integralmente aos dois
aparelhos; magia, arma de longo alcance, encantamentos e equipamentos de chefes não
participam desta primeira etapa.

Os dois celulares devem usar o mesmo IP do computador, código de sala e porta.
Se o Firewall do Windows solicitar autorização, permita o Python em redes
privadas. O servidor HTTP fica restrito ao próprio computador por padrão; a
porta UDP continua acessível aos dois aparelhos. Fechar o terminal encerra a
interface web e o relay. Também é possível iniciar manualmente:

```powershell
Set-Location .\lan-multiplayer
python -m lan_bridge.relay_web
```

A interface carrega `assets/fonts/sakkal-majalla-bold.ttf`, a mesma fonte
utilizada pelo lobby LAN dentro do APK, sem instalá-la globalmente no Windows.
O relay UDP, o servidor HTTP e o front-end permanecem separados: alterações em
`lan_bridge/web/` não modificam o protocolo da luta.

Antes de gerar uma build, consulte
[`docs/LAN-MODE-DEVELOPMENT.md`](docs/LAN-MODE-DEVELOPMENT.md). O APK original,
builds, saves, backups e artefatos temporários permanecem fora do Git.
