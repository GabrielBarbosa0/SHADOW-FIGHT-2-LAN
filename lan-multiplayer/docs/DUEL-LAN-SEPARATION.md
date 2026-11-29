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
