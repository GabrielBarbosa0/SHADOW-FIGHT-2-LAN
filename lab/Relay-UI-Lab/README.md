# Shadow Fight 2 LAN — Laboratório do Relay

Protótipo visual local para reformular a interface gráfica do relay antes de
transportar o desenho aprovado para `lan-multiplayer/lan_bridge/relay_gui.py`.

## Executar

Abra `ABRIR-LAB.bat` ou `index.html`. Não há dependências, build ou servidor.

O laboratório simula os estados do relay, os cartões dos dois jogadores, o
registro de atividade e o bloqueio das configurações. Ele não abre sockets UDP,
não acessa o Firewall e não substitui a interface Python atual.
