# p151 — reconciliacao do modelo completo (experimental)

28/11/2026. Continuidade da p150. Motivacao: screenshot do usuario com linhas
vermelhas e lutadores deslocados entre telas. Nao considerar pixels como
coordenadas fisicas; enquadramento e simulacao precisam ser separados.

## Diagnostico e ensaio de controle

`SF2LAN_TRACE_SPATIAL` registra a cada 30 ticks: papel, geracao, relogio da
simulacao, posicoes P1/P2 e separacao horizontal; tambem registra posicao
recebida, anterior, alvo, idade local do pacote e offset de calibracao.
Nao subtrair relogios de parede de aparelhos distintos. Capturas sequenciais
nao correspondem necessariamente ao mesmo frame.

Controle p150 com somente telemetria: `tmp/p151-baseline-emulator-*.log`.
O offset inicial foi zero nos dois peers; portanto retirar a calibracao nao
corrigiria esse ensaio. Em P2, tick1500, o root local estava em x788.341 antes
da escrita e o alvo recebido em x773.139. A amostra seguinte podia mostrar
o root correto apesar de o restante da apresentacao continuar divergente.
Readback do root sozinho NAO prova sincronismo do esqueleto nem das hitboxes.

## Caminho nativo confirmado por disassembly

- Fighter `HPDIKFPFIEI` +0x250: `MKOAKJBABIJ`, modelo de nos.
- Getter `BCJBEELDLAB` 0x339FB0C chama 0x32B82D4; este retorna
  modelo+0x30 (root `ILLIPBFOIJK`) -> +0x38 (vetor `HPBNEIIKOKK`).
- `ILLIPBFOIJK` possui vetores +0x38 e +0x40. Os floats ficam em +0x10/14/18.
- Hook antigo `LODMPBBLOPJ`, 0x3321460, copia somente root+0x38 via
  0x2FA6F44. Escrever esse vetor nao desloca todos os outros nos.
- `MKOAKJBABIJ.MDLFPNCAJIK`, 0x32B7FD8, percorre modelo+0x10 -> lista+0x28,
  soma o delta aos dois vetores de cada no via 0x2FA6C98 e termina chamando
  `CKDMABPPOGP` 0x32B5E74 (atualizacao derivada do modelo).
- A funcao de soma le apenas os tres floats. O argumento delta nao e retido
  pelo caminho verificado; o experimento usa vetor temporario na pilha com
  cabecalho copiado, sem alocar objetos gerenciados a cada frame.

## Alteracao isolada

Somente com `SF2LAN_EXPERIMENT_MODEL_TRANSLATION`:

1. Nao sobrescrever isoladamente o root no hook de copia.
2. Apos `original_fight_scene_fixed_update`, obter o alvo remoto fresco.
3. Calcular delta = alvo - root atual e chamar a translacao nativa do modelo.
4. Aplicar somente ao lutador do outro peer, preservando autoridade P1/P2.

Mantem calibracao por geracao e rejeicao de estado velho; descarta deltas nao
finitos ou superiores a 1000 unidades por eixo (limite defensivo experimental,
nao regra de arena validada). Nao altera seletor de acoes, equipamentos,
supressao de IA, controle local ou protocolo. O caminho de combate existente
continua no hook antigo; nao e validado/ampliado por esta etapa.

O primeiro ensaio de translacao pulava inteiramente o hook antigo, incluindo
combate. Isso foi ajustado antes da biblioteca final para preservar esse
caminho; nao usar `libsf2lanhook-p151-model-translation.so` como release.

## Validacao parcial

Primeiro ensaio: recuo, salto e KatanaSlash de P1 e P2; capturas antes/depois
mostram melhor alinhamento normalizado, armas preservadas e nenhum lutador
invisivel. Auditor: 47 acoes de P1 e 48 de P2 aplicadas exatamente em sequencia.
IA suprimida registrada. O primeiro par de logs, capturado com screenshots
entre os peers, tinha um evento adicional no segundo arquivo; nova coleta
consecutiva sem screenshots confirmou sequencias completas. Nao esconder
essa diferenca de janela como perda nem como prova de entrega de outro ensaio.

52 testes Python passaram; compilacao ARM64 com e sem flags passou.
Os testes Python nao validam fisica IL2CPP. Ainda faltam colisao, jitter,
reconexao, mudanca de round, zoom/camera e divergencia durante ataques longos.
Nao declarar sincronizacao perfeita com base em screenshots de repouso.

## Reproducao e rollback

Biblioteca final repetiu recuo, salto e golpe para cada papel e tres recuos
adicionais por jogador. Auditor final: 48 eventos de P1 e 48 de P2, todos
aplicados na sequencia. Evidencias versionadas em `evidence/p151-final-*.txt`
e controle em `evidence/p151-baseline-*.txt`. Screenshots finais locais:
`tmp/p151-final-emulator-5554.png` e `5556.png`; mostram alinhamento aproximado
apos deslocamentos grandes, com personagens visiveis, espadas e facing
preservados. Capturas sequenciais (90/89 no relogio), nao prova frame a frame.
No ultimo registro P2, root anterior x608.327, recebido x608.335, separacao
local P1/P2 731.085; nao se observou o deslocamento fixo de ~15 do controle.
Nao generalizar uma amostra para todas as acoes.

APK: `dist/Shadow-Fight-2-Definitive-Edition-LAN-prototype-151-experimental.apk`.
SHA256: `A5255F6033FD5FF8B954A60B9D1684607F5F75E5CC4E2B9CD18230D1A86DEB75`.
Assinaturas v2/v3 verificadas. Native final, confirmado dentro do APK e nos
dois MuMu: `2F54ACEACD2B8A1840887DC148F0710C44CC2667458C6F652363DB5B43C17DB1`.
Nos MuMu foi trocada apenas a biblioteca; nao reinstalado o APK completo.
Relay sem atraso artificial. Intermediarios grandes limpos pelo repacker.

Na raiz, `repack-lan-native.ps1` aceita `-TraceSpatial` e
`-ExperimentalModelTranslation`. Flags desligadas por padrao.
Usar APK base p150 e saida nova; nao sobrescrever original nem save.
Rollback nativo: `tmp/libsf2lanhook-p150-release.so`; APK p150 preservado.
Somente emulator-5554/emulator-5556 usados. Poco nao acessado.

Esta e uma correcao experimental do caminho espacial, nao conclusao da
sincronizacao LAN e nao novo checkpoint de multiplayer completo.
