# Combate autoritativo — investigação p152

Base de rollback: `80da9de` (p151). **Etapa não concluída; nenhum checkpoint de combate aprovado.**

## Retomada — resultado dos testes de 28/11/2026

Foi gerada e instalada **somente nos dois MuMu** a APK
`dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-152-hp-experimental.apk`.
SHA-256: `4DD6CF5A3AA44E1101CD568F759DF18D5665D733E97EF38BB6BC68A891DE752D`.
Assinaturas v2/v3 verificadas. A base p151 não foi substituída.

Compile flags: `SF2LAN_EXPERIMENT_MODEL_TRANSLATION` e
`SF2LAN_EXPERIMENT_HEALTH_AUTHORITY`; Java também reconstruído. Para repetir a
build, usar `repack-lan-native.ps1` com `-ExperimentalModelTranslation
-ExperimentalHealthAuthority -RebuildBridge` e caminhos de saída novos.

### Implementação experimental de HP (não confundir com sonda)

- Pacote separado `COMBAT_HP=20`, schema 1, 32 bytes big-endian:
  sessão, versão, sequência, epoch, HP float, dono, flag de morte, resultado observado.
- Apenas o HP do dono é publicado. O receptor rejeita outro dono, sessão errada,
  payload/schema inválido, HP não finito/fora de 0..1 e sequência repetida/antiga.
- Snapshot coerente protegido por mutex. A thread de rede não toca objetos IL2CPP.
- A réplica bloqueia a redução local de HP no setter; a thread da simulação
  aplica o valor absoluto recebido, sem delta cumulativo ou reemissão como dono.
- Canal antigo de “dano/round” (magia) não é aplicado nesta configuração.
- Aplicação limitada a `epoch=0`, resultado local/remoto 0 e snapshot <500 ms.
  Sem cura no preset canônico, não aceita aumentar HP dentro desse intervalo.
- `epoch` usa provisoriamente soma das vitórias em Profile +0x118. **Isso não é
  uma solução geral para rounds/empates.** Deve ser substituído por ciclo/epoch
  explícito e handshake de transição antes de liberar combate além do round inicial.
- KO, flag de morte e resultado são observados, **não sincronizados ainda**.

### Evidência obtida

Logs compactos: [P1](evidence/p152-hp-5555.txt), [P2](evidence/p152-hp-5557.txt).

1. Golpe de P1: P2 calculou HP `1 -> 0.98399967`; P1 aplicou exatamente esse
   valor (sequência 1005), com readback idêntico.
2. Golpe de P2: P1 calculou HP `1 -> 0.98399967`; P2 suprimiu sua escrita local
   e aplicou o valor recebido (sequência 3935), com readback idêntico.
3. Segundo golpe em P2: HP `0.98399967 -> 0.967999339`; P1 suprimiu o cálculo
   local e aplicou a sequência 7659, sem somar o dano novamente.
4. Auditor: 1 redução autoritativa em P1, 2 em P2, 3 aplicações correspondentes,
   2 supressões, nenhum readback divergente/aplicação duplicada nos eventos capturados.
5. Entradas de ambas as instâncias produziram ações KatanaStep/Slash. Código de
   IA, equipamentos e reconciliação espacial não foi alterado. Isso não substitui
   o teste prolongado de ausência de IA nem a validação de todos os controles.
6. 61 testes Python passaram, incluindo codec e auditor de HP. O auditor NÃO
   certifica KO, rounds ou vitória.

Executar dentro de `lan-multiplayer`:

```powershell
python -m unittest discover -s tests -q
python -m lan_bridge.combat_audit docs/evidence/p152-hp-5555.txt docs/evidence/p152-hp-5557.txt
```

### Falha confirmada no limite de round

Após timeout, P2 registrou resultado 6 (PvpTimeOut) e reset de HP para 1.
A tela superior ficou com tempo 150, uma vitória marcada e **arena sem lutadores**.
Não atribuir essa falha à alteração de HP sem comparar com p151; a causa ainda
não foi isolada. Captura local: `tmp/p152-hp-round.png`; logs completos:
`tmp/p152-hp-final-5555.log` e `tmp/p152-hp-final-5557.log`.

Os dois jogos foram encerrados após capturar evidência para não continuar
simulando a transição defeituosa. A APK experimental p152 continua instalada;
nenhum Poco foi acessado, nenhum users.xml foi substituído e nenhum commit foi feito.

**Próximo trabalho:** reset/handshake do ciclo de round, limpeza das filas e
caches de ação/posições no reinício, consenso de KO/timeout/resultados baseado
nos estados dos dois donos. Não aprovar p152 como multiplayer completo.

## Correção crítica do mapeamento anterior

Disassembly ARM64 da biblioteca local DE mostrou que os nomes antigos no hook
não correspondem aos métodos reais. Não tratar telemetria antiga como prova de dano.

| RVA / campo | Evidência estática |
| --- | --- |
| `0x339CF90` | Soma carga de magia em Fighter `+0x3B0`; condicionado ao contador `+0x3C4`. Não aplica HP. |
| `0x339B580` | Setter da carga, limitada a 0..1. |
| `0x33A6D0C` | Getter da carga, antes chamado `fighter_damage_get`. |
| `0x3397894` | Processa carga/contador e publica `CKDAFACCIML` com enum `MagicButton=12`; não resolve rounds. |
| `0x33A8604` | Getter do contador de magia, antes chamado `rounds_lost`. |

Os campos `damage/rounds` do pacote antigo, portanto, **não são confiáveis para
combate**. A build de sonda preserva a lógica p151 para comparação; não usa esses
campos para alegar sincronização de vida.

## Caminho de vida identificado

| RVA / campo | Função / observação |
| --- | --- |
| Fighter `+0x148` | Profile da instância de combate. Não editar users.xml. |
| Profile `+0x208` | `JOFPMLEOHFK`, ObscuredFloat de vida atual. |
| Profile `+0xF4` | ObscuredFloat usado como teto de vida pelo setter. |
| Profile `+0x24C` | `DLKKPPAIMGM`: quando ativo, setter copia vida máxima em vez do argumento. |
| Profile `+0x10E` | Sinalizador setado quando vida chega a zero; semântica completa ainda em investigação. |
| `0x339A6EC` | Getter float real de HP: lê Fighter.Profile +0x208 e decodifica. |
| `0x33A8E8C` | Fighter.FBMFNGGGEBJ(float), delega ao setter do Profile. |
| `0x3168B04` | Profile.FBMFNGGGEBJ(float), grava HP absoluto e limita a 0..máximo; respeita +0x24C. |
| `0x316D370` | Profile.MPMJFNNAMFI(float), soma delta e chama setter. |
| `0x316E3CC` | Outro caminho de soma de delta; via Fighter `0x33A83E8`. |
| `0x316E11C` | Soma delta e verifica HP <=0, marcando Profile +0x10E. Sem xrefs diretas encontradas. |
| `0x316E178` | Testa HP <=0. |
| `0x33A853C` | Fighter consulta o teste acima e inverte: vivo. |
| `0x300551C` | PlayerLifeBar lê Profile +0x208. Confirma vínculo HUD/vida, não autoridade por si só. |
| Fight `+0xD8` | Enum DPPMAEBGMME de resultado; observar antes de decidir ponto de aplicação. |
| Profile `+0x118` | Vitórias: ScreenModel lê em `0x336CACC` e chama RoundsPanel.UpdateVictories (`0x341D83C`). |

Resultado DPPMAEBGMME: None=0, Win=1, Lose=2, TimeOut=3, RingOut=4,
ZeroHealth=5, PvpTimeOut=6. Candidatos para próxima investigação: código de
incremento de vitórias em `0x34EDE50`, despacho de resultado `0x34ED648`,
seleção de resultado `0x34F208C`, caminho de timeout `0x34EF7E0`/`0x34EF8D8`.
Esses candidatos não foram chamados artificialmente nem certificados como hooks seguros.

Xrefs diretas do setter Profile: `3168AF4`, `316D3DC`, `316E408`,
`33A8EA0`, `34E62D8`, `34E62F8`, `34EB8FC`, `34EBA64`, `34F6104`, `34F6268`.
Podem existir escritas inline e chamadas indiretas não cobertas por esta lista.

## Sonda implementada

`SF2LAN_TRACE_COMBAT` / `-TraceCombat` ativa observação do setter real e amostras
de HP a cada 30 ticks, incluindo papel, jogador, HP anterior/pedido/final,
forceMax, sinalizador +0x10E e resultado. Não altera esses valores. O getter é
chamado na thread de simulação, nunca pela thread de recepção da rede.

O scanner de xrefs agora lê os encodings B/BL de largura fixa em segmentos
executáveis; a desassemblagem linear anterior podia parar em dados/instruções
não reconhecidas e perder chamadas posteriores. Candidatos ainda exigem inspeção.

## Trabalho restante obrigatório

1. Confirmar a sonda com golpes reais nos dois MuMu; correlacionar HP e HUD.
2. Localizar hit confirmation, escritas inline, KO e transições de round.
3. Substituir a falsa autoridade de magia por estado HP versionado, com sessão,
   round/epoch, sequência e dono explícitos; não reinterpretar pacotes antigos.
4. Impedir alterações não autoritativas, sem suprimir controles/reação do dono;
   aplicar snapshots absolutos sem reenviar/aplicar delta duas vezes.
5. Resolver consenso de resultado (incluindo KO duplo/timeout) a partir dos
   estados de cada dono; validar fim de luta em ambas as instâncias.
6. Testar os sete critérios do pedido antes de checkpoint. Nada está aprovado
   apenas porque compila ou porque os personagens se movem.
