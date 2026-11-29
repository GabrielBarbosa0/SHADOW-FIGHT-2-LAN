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

### Próximo passo preciso

Localizar a fábrica/lista que cria o descritor `ABEJDADOLIF` associado ao
`FightConfig`, ou criar uma instância transitória válida com os mesmos campos
que o preparador interno espera. Depois, chamar o preparador com cópias do
descritor e do `FightConfig`, `progression=false`, sem passar por
`InfoBattle.OnFightButtonClick`. Validar que `ActionButtons`, `Stick` e
`FightScene.CreateFight` inicializam antes de considerar a separação concluída.

Evidência resumida: `docs/evidence/p178-independent-arena.txt`.
