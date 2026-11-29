# Sincronização das mensagens de golpe — p169

## Objetivo

Espelhar as mensagens cosméticas de combate `CRITICAL`, `SHOCK`, `HEAD HIT`
e `COMBO` nas duas instâncias sem alterar dano, vida ou autoridade da luta.

## Mapeamento IL2CPP

| Método | RVA |
| --- | ---: |
| `ComboModel.CreateComboStrike(int)` | `0x333B914` |
| `ComboModel.CreateShock()` | `0x333BFCC` |
| `ComboModel.CreateCritical()` | `0x333C438` |
| `ComboModel.CreateHeadStrike()` | `0x333C4B4` |
| `ScreenModel.Render(bool)` | `0x336BCE8` |

Campos usados em `ScreenModel`: `_Type` em `+0x20` e `_comboModel` em
`+0x60`. O hook de render mantém o `ComboModel` atual de cada lado; isso
evita executar métodos Unity a partir da thread UDP.

## Protocolo

- `HIT_NOTICE` (`21`): sessão, sequência, tipo, lado e valor.
- `HIT_NOTICE_ACK` (`22`): sessão e sequência aplicada.
- Fila confiável de 32 eventos no nativo.
- O ACK só é produzido depois que o `ComboModel` remoto cria o item visual.
- Um guard local impede que a reprodução remota publique o mesmo evento de
  volta e forme um loop.
- ACK repetido é limitado a uma vez a cada 250 ms até o emissor remover o
  evento da fila.

O canal é deliberadamente separado de `COMBAT_HP`: essas mensagens não
confirmam acerto e não modificam dano, HP, round ou resultado.

## Evidência nos dois MuMu

Teste realizado somente em `127.0.0.1:5555` (P1) e
`127.0.0.1:5557` (P2), com o APK original e os `users.xml` preservados.

Eventos observados durante combate real:

```text
P1 publish seq=1 kind=1 side=1 value=0  # CRITICAL
P2 applied seq=1 kind=1 side=1 value=0
P1 publish seq=3 kind=3 side=1 value=0  # HEAD HIT
P2 applied seq=3 kind=3 side=1 value=0
P1 publish seq=6 kind=4 side=1 value=3  # COMBO x3
P2 applied seq=6 kind=4 side=1 value=3
```

O relay também registrou `HIT_NOTICE` e `HIT_NOTICE_ACK`. A primeira captura
visual manteve `CRITICAL!` por mais tempo no P1 porque a conquista
“Cuidadoso” pausou aquela tela; o log nativo confirma que o P2 já havia
criado o mesmo evento.

`SHOCK` usa a mesma fila e o mesmo caminho de reprodução, com
`ComboModel.CreateShock`, mas ainda não ocorreu naturalmente na sessão de
validação. Ele permanece como teste visual dirigido futuro; não há evidência
fabricada para esse caso raro.

## Garantias e rollback

- IA, controles P1/P2, posição, ações, equipamento e combate autoritativo não
  foram alterados.
- O APK de origem nunca é sobrescrito.
- Rollback imediato: commit `872c18d` e APK p167.

