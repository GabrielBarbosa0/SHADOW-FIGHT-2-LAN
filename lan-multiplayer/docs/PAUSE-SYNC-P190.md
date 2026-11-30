# Sincronização de pausa LAN — p190

## Resultado

A p190 sincroniza pausa e retomada nos dois sentidos. Qualquer jogador pode
abrir o pause e qualquer jogador pode continuar; a interface e a simulação são
alteradas nas duas instâncias.

APK validado:

- `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-190-pause-complete.apk`
- SHA-256: `C407B4C6398D6E1DAAA71BA868621A721B2A6531D7EBBDEB9ADFA404F0553A4C`

## Protocolo

- `PAUSE_STATE` (`25`): `roundId`, geração e estado `paused`.
- `PAUSE_ACK` (`26`): `roundId` e geração confirmada.
- O estado é confiável, idempotente e limitado ao round ativo.
- Uma geração antiga ou repetida não altera o estado nativo.

## Pontos IL2CPP usados

- `PreFight.OpenPauseScreen`: RVA `0x31E2EC4`.
- `PreFight.ClosePauseScreen`: RVA `0x31E3574`.
- `PreFight.Render`: RVA `0x31E34F0`.
- `PauseScreen.OnPlayClick`: RVA `0x34C6364`.
- `ApplicationController.Update`: RVA `0x32458E8`.
- O `PauseScreen` ativo é armazenado em `PreFight + 0x90`, confirmado pelo
  ARM64 de `OpenPauseScreen` e `ClosePauseScreen`.

`ApplicationController.Update` é o ponto global que permanece ativo enquanto
a luta está congelada. A retomada remota executa a lógica de
`PauseScreen.OnPlayClick` e o fechamento de `PreFight`, na thread principal do
Unity. Isso evita os dois estados incompletos encontrados durante o diagnóstico:
relógio parado sem overlay e relógio correndo sob overlay.

## Compatibilidade Android 12

O instalador nativo usa um pool de páginas de trampolim ARM64 próximo aos
grupos de hooks. A alocação procura páginas livres com `MAP_FIXED_NOREPLACE`
dentro do alcance de branch e valida o fallback. Isso substitui a tentativa
única que falhava no MuMu Android 12 quando o `mmap` devolvia uma página além
do alcance de ±128 MiB.

## Evidência de validação

Ambas as instâncias MuMu Android 12 usaram a p190, o mesmo relay UDP `24190` e
uma luta LAN real:

1. P1 abriu o pause: as duas telas exibiram `Pause` com cronômetro `125`.
2. P2 clicou em continuar: ambos os overlays fecharam e os cronômetros voltaram
   a avançar (`143`/`142` na captura sequencial).
3. P2 abriu o pause: as duas telas exibiram `Pause` com cronômetro `116`.
4. P1 clicou em continuar: ambos os overlays fecharam e os cronômetros voltaram
   a avançar (`111`/`110` na captura sequencial).
5. Os logs registraram `Pausa LAN local`, recebimento, ACK e
   `Pausa LAN remota aplicada` para pausa e retomada.
6. Os 73 testes automatizados do módulo LAN passaram antes da geração da build.

A diferença de um segundo nas capturas de retomada é consequência das duas
capturas ADB serem sequenciais; durante o pause, o valor permaneceu idêntico nas
duas telas.
