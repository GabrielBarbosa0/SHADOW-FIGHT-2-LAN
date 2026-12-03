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

Abra `Relay-UI-Lab/ABRIR-LAB.bat`. O protótipo simula a interface web do relay,
os estados de conexão, os cartões de P1/P2 e a atividade da sala. Ele não abre
portas UDP e permanece separado da interface funcional.

## Save Manager UI Lab

Abra `Save-Manager-UI-Lab/ABRIR-LAB.bat`. O protótipo apresenta em HTML, CSS
e JavaScript a referência visual do Save Manager: presets, campanha, recursos,
equipamentos, aparelho ADB, geração, backup e aplicação segura. Todas as
operações são simuladas; o laboratório não lê XML, não executa ADB e não altera
a interface web funcional.

Os laboratórios reutilizam os favicons SVG canônicos de
`assets/icons/favicons/`: disco para o Save Manager, rede para LAN/relay e
pacote validado para o instalador MuMu.

## MuMu Installer UI Lab

Abra `MuMu-Installer-UI-Lab/ABRIR-LAB.bat`. O protótipo simula a seleção de
APKs da pasta `dist`, os estados de `emulator-5554` e `emulator-5556`, o
progresso sequencial da instalação e a validação final. Ele não executa ADB nem
instala arquivos. O frontend aprovado foi portado para a versão funcional em
`mumu-installer/mumu_installer/web/`, com o backend Python servindo somente em
loopback.

## LAN Build UI Lab

Abra `LAN-Build-UI-Lab/ABRIR-LAB.bat`. O protótipo simula a escolha do APK-base,
o perfil Java/nativo, a pré-validação e a geração de uma nova build em `dist/`.
Ele não compila, não assina e não instala APKs; a instalação permanece separada
no MuMu Installer.
