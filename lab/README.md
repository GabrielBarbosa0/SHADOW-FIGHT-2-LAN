# lab

Laboratórios independentes para validar interfaces e mecânicas antes de alterar,
recompilar e reinstalar o APK. Nada nesta pasta é injetado automaticamente no
jogo.

## LAN UI Lab

Abra `LAN-UI-Lab/ABRIR-LAB.bat`. O protótipo roda no navegador e permite testar
o botão vetorial de rede, a interface, os três botões de ação e diferentes
estados da sala. O fundo alterna entre as capturas do dojo e da arena do duelo.

Quando um conceito for aprovado, ele deve ser traduzido conscientemente para os
componentes Android em `lan-multiplayer/lan_bridge/android`; o laboratório não é
uma fonte automática de código Android.

## Relay UI Lab

Abra `Relay-UI-Lab/ABRIR-LAB.bat`. O protótipo simula a interface desktop do
relay, os estados de conexão, os cartões de P1/P2 e a atividade da sala. Ele não
abre portas UDP e não altera a interface Python atual.
