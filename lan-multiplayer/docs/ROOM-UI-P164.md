# Sala LAN — primeira interface (p164)

## Escopo e estado

Pedido: criar/entrar/sair de salas e repetir partidas sem depender do Duelo
da campanha marcado como Completed. Equipamento continua canônico, sem seletor.

Esta candidata implementa a **interface de conexão**, não o fluxo completo de
arena. O aviso é explícito na própria tela. Não considerar Completed corrigido,
nem chamar a conexão de partida jogável antes do teste do ciclo completo.

## Implementação

- `LanRoomOverlay`: botão LAN na Activity Unity; criar sala como P1, entrar
  como P2 por IPv4 + código, status da conexão e desconexão confirmada.
- Mesmo código nos dois aparelhos; UDP 24190. Sem descoberta automática.
- Preferências próprias guardam somente IP e código; nenhum users.xml editado.
- Bootstrap passa a abrir a interface, sem auto-conectar ao arquivo de testes
  `sf2lan.properties`. Esse arquivo não é removido nem sobrescrito.
- Abertura em worker; socket pertence ao thread de transporte. Saída pede
  parada, envia DISCONNECT e limpa o estado nativo antes de liberar nova sala.
- Nova sala ignora a geração da arena anterior até uma nova CreateFight.
- Controle nativo, IA, equipamentos e correção de vitória/derrota p163 mantidos.

## Limites a resolver antes de entrega completa

1. Comando de abertura de arena na thread Unity, sem usar o botão de campanha.
2. Configuração transitória por partida, sem modificar a configuração do mapa.
3. Acordo dos dois jogadores para iniciar; repetir com nova geração/identidade.
4. Saída durante combate com cancelamento coordenado (a tela atual avisa que
   desconectar não equivale a abandonar uma luta).
5. Limpar o ciclo terminal e retornar à sala depois do OK em ambos os aparelhos.

Não chamar `FightScene.RestartFight` supondo que implemente revanche:
RVA 0x3234C64 nesta DE apenas verifica FightScene+0x90 e retorna (ou falha se
nulo), conforme disassembly. O nome do método não prova funcionalidade.

## Ambiente de teste

Os dois MuMu usam o mesmo IPv4 NAT 10.0.2.15 em redes isoladas. Esse endereço
não liga uma VM à outra diretamente. Conexão direta entre celulares no mesmo
Wi-Fi não está validada por isso. O relay de desenvolvimento no PC pode ser
usado para verificar a negociação via 10.0.2.2, mas não prova host direto.

Build candidata baseada na p151 permitida pelo repack, substituindo bridge Java
e hook nativo atuais (inclui as correções p163). Preservar p163 para rollback.
Testes Python existentes: 67 passaram. Compilação/validação visual em andamento.

## Evidências p164 (28/11/2026)

APK assinado/verificado e instalado nos dois MuMu, sem limpar dados.
SHA-256: `F2FA045C691C186165C251AFD4488B5AA2C66E891FDCF65855DA1291C5F2FE57`.

- Botão LAN abre o formulário no dojo nas duas resoluções.
- CRIAR SALA abre socket host UDP 24190, confirmado no log às 22:41:49.346.
  Tela mostra P1 aguardando; botões duplicados ficam desabilitados.
- SAIR DA SALA pede confirmação, fecha o transporte e libera criar/entrar.
- Ambos entraram por IP 10.0.2.2 no relay de desenvolvimento. Negociação de
  equipamento fixo foi confirmada por 2/2 ACKs, fingerprint e76d7b67c0a1f42a.
- P2 saiu pelo botão e entrou novamente sem reiniciar o jogo; nova negociação
  confirmada por 2/2 ACKs, fingerprint 951274bd24171600.
- Bug visual encontrado: ambos se identificavam como P2 por usar modo client
  em vez do papel negociado pelo relay. Candidata p165 usa localPlayerRole
  volatile e preserva erros de conexão depois do fechamento do socket.

Capturas locais: `tmp/p164-host.png`, `tmp/p164-leave-confirm.png`,
`tmp/p164-connected-5555.png`, `tmp/p164-connected-5557.png`.
Relay: `tmp/p164-relay.log`. Esses testes validam UI/transporte, NÃO arena.

## Pontos nativos para continuar

- `MapScene.Update`: 0x35212C0, candidato a consumir pedidos na thread Unity.
- `MapScene+0xD0`: InfoBattle; `InfoBattle+0xC0`: ABEJDADOLIF.
- `InfoBattle.GetCurrentFight`: 0x34FF8B4.
- `InfoBattle.OnFightButtonClick`: 0x3501690; contém ramificação específica
  para modo 7 em 0x3501834. Não chamar da UI Java nem supor que ignora os
  bloqueios do mapa. Caminho ainda precisa ser acompanhado e desacoplado.
- Configuração original do duelo observado: modo 7; identidade mountain,
  samurai_spirit, RANDOM_EQUIPMENT. Não reutilizar a configuração mutada
  do combate anterior como se fosse uma configuração original nova.

Nenhum desses novos métodos nativos foi chamado ou modificado nesta etapa.

## p165 instalada e verificada

SHA-256: `3F276168DF11D81495A4470A488317D50C27DDE2A38677BAA3F5471C35BF7418`.
APK: `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-165-room-role.apk`.
Instalação incremental nos dois MuMu, sem limpar dados. A p163 permanece intacta.

As telas agora mostram P1 no MuMu 5555 e P2 no 5557. Ambos mostram jogadores
conectados. Relay confirmou 2/2 ACKs, fingerprint 9ae5f4e45d329ecc.
Capturas: `tmp/p165-connected-5555.png`, `tmp/p165-connected-5557.png`.
Log: `tmp/p165-relay.log`. Nenhuma partida foi iniciada por este menu.
Nenhum checkpoint de sala/arena completa foi criado.

Para continuar: implementar abertura segura e repetível de arena na thread
Unity; não repetir a implementação do formulário ou tratar o relay como prova
de host direto. O relay de teste foi deixado ativo para a inspeção do usuário.
