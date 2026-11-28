# Entrega de eventos terminais — p160 (experimental)

Base de código: `ae19057`. Rollback solicitado preservado: `80da9de`.
Não é checkpoint de combate concluído.

## Evidência recuperada da p159

Logs recuperados dos dois MuMu em `tmp/p159-recovered-5555.log` e
`tmp/p159-recovered-5557.log` (arquivos locais, não versionados):

- Epoch 0: P1 confirma timeout em 16:37:04.888; P2 confirma replay em
  16:37:04.956. Placar observado nos logs: 1–0.
- Epoch 1: P1 confirma timeout em 16:39:40.223; P2 confirma replay em
  16:39:40.290. Placar observado nos logs: 2–0.
- Isso NÃO comprova KO nem tela final de vitória/derrota.

## Correções desta etapa

1. `hooked_fight_scene_fixed_update` consome snapshots de combate antes de
   `should_hold_lan_fight`. Antes, o retorno antecipado de pacing podia impedir
   o processamento do KO que encerraria a espera. A coleta após a simulação
   continua existindo para publicar dano recém-calculado.
2. `JIPGBKGMLHJ` (`0x34EDC50`) ignora novo evento terminal já confirmado na
   mesma epoch, evitando repetir a atualização de vitórias (`Profile+0x118`).
   A proteção e a supressão de autoridade ficam restritas ao experimento LAN.
3. Um snapshot KO do dono permanece com HP zero e dead=1 durante a epoch,
   mesmo se a limpeza nativa restaurar HP em `Profile+0x208`.

Mantidos: conversão KO nativo result=0 para wire result=5, replay nativo
result=0, estado da luta em `Fight+0x190`, resultado em `Fight+0xD8`, IA
desativada, equipamentos e controles existentes. Nenhuma edição de save.

## Verificação

- 67 testes Python passaram.
- Teste C de terminal compilado ARM64 e executado com sucesso no MuMu P1;
  inclui duplicata na mesma epoch e aceitação em epoch seguinte.
- APK gerado e instalado nos dois MuMu, sem substituir a base p159.
  SHA-256: `CF465581D1A2ED5074DA92C9A3131FA4A0D6D4F3796A97A3297D27B882D39846`.

### Teste real p160 — 28/11/2026

- P1 atacou P2 por controles Android. HP de P2 chegou a zero naturalmente
  às 16:54:08.419; confirmação autoritativa de P2 às 16:54:08.435;
  confirmação remota de P1 às 16:54:08.489 (~54 ms).
- Auditor de terminal aprovou epoch 0: uma confirmação local, uma remota,
  uma aplicação; ambos com HP zero e placar 1–0. Evidências compactas:
  `evidence/p160-ko-epoch0-5555.txt` e `p160-ko-epoch0-5557.txt`.
- Problema encontrado: stage 3->1 em P1 às 16:54:11.348 e P2 às
  16:54:16.526. Diferença de 5,178 s. Confirmar o KO não sincroniza a duração
  da animação de morte/encerramento. Falta barreira de início do próximo round.
- Ataques de P2 também reduziram HP de P1 e foram replicados (por exemplo,
  0.93806988 -> 0.931105316). Não foi validado KO de P1 neste teste.
- Epoch 1 terminou por timeout: P1 confirmou às 16:56:51.937 e P2 às
  16:56:51.991, placar 2–0 em ambos. Evidências em
  `evidence/p160-full-terminals-5555.txt` e `p160-full-terminals-5557.txt`.
- Capturas locais `tmp/p160-end-5555.png` e `p160-end-5557.png` mostram
  placar 2–0; `tmp/p160-result-5555.png` e `p160-result-5557.png` mostram
  depois o cenário vazio, sem conclusão correta da saída da luta.
- Não foi feito novo checkpoint. IA não foi reativada no código/build,
  mas falta teste isolado de ausência de entrada após estes testes de combate.

Logs completos: `tmp/p160-live-5555.log` e `tmp/p160-live-5557.log`.
Não interpretar o auditor de um único terminal como aprovação de toda a luta.

## Pendências para aprovação

KO por golpes reais nos dois sentidos; exatamente uma atualização de placar;
reinício de round; encerramento final nas duas telas; controles P1/P2 e IA
inativa; nenhuma divergência de HP. Capturar logs continuamente com a tag
`SF2LAN-NATIVE` (não `SF2LAN`) para não perder os eventos na rotação do logcat.
