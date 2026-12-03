# Plano: validação de armas e seleção de equipamento por ato

Data: 03/12/2026. Estado: planejamento aprovado pelo usuário; não implementado.
Referência: candidata p219 sobre `6d2e608` com alterações locais,
SHA-256 `505B2E2FB8B0B0C539EEF926405B77D130EBCD9C798CED301141ECF10C135B61`.

## Resultado manual relatado

No retorno após a entrega da p219, o usuário relatou que os movimentos de algumas
armas entram em conflito com a sincronização de posição. Segundo o relato, o
problema já ocorria em builds anteriores com arsenal além do Ato I. Ainda não
foram identificados os IDs das armas nem coletados logs deste ensaio; a relação
com a reconciliação espacial é uma hipótese de investigação, não causa provada.
O relato não certifica todas as armas do Ato I como livres de regressões.

Também voltou a ocorrer a regressão visual de vida: depois de reiniciar o round,
a barra de um personagem na instância 2 permaneceu reduzida. Instância 2 não
identifica necessariamente o papel P2 nem o lado mundial afetado. HP real,
época e valores animados da HUD ainda precisam ser comparados nos dois clientes.
O reset visual introduzido na p217 não encerrou esse defeito.

O teste é associado à candidata recém-entregue por contexto; a hash instalada
nas VMs não foi auditada neste retorno. Não houve novo teste automatizado,
alteração de runtime, build ou instalação para este registro.

## Etapa 1: testar arma por arma

Fixar arma e demais equipamentos para reproduzir cada caso, evitando sorteios
entre tentativas. Primeiro isolar a arma, sem magia, ranged ou encantamentos.
Repetir com a arma em P1 e em P2, comparando o mesmo lado mundial nas duas telas.

Para cada ID registrar: ato, APK/hash, seed/loadouts, papel, golpe ou movimento,
resultado esperado/observado, logs e situação (não testado, aprovado no cenário,
reprovado ou inconclusivo). Validar caminhada, saltos, rolagens, golpes que
deslocam o lutador, colisão, crítico, parede, troca de lado, dois rounds e uma
segunda partida. Automação, se usada, limitada a três golpes com cerca de 1,5 s
entre eles, conforme a política do projeto.

Comparar ação/fase e posição publicada pelo dono com a posição aplicada no peer
para localizar o conflito. Corrigir a causa identificada e repetir o caso antes
de aprovar a arma. Depois testar combinações com ranged/magia conforme o ato.
Presença no inventário ou seleção por ato não representa validação de gameplay.

## Etapa 2: seletor de Atos I–VII no relay

O ato escolhido restringe o sorteio aos itens daquele ato, sem acumular itens dos
atos anteriores. Esta é uma regra do produto solicitada pelo usuário, não uma
afirmação sobre desbloqueios da campanha original.

| Ato selecionado | Arma, armadura e elmo | Longo alcance | Magia |
| --- | --- | --- | --- |
| I | somente do Ato I | desativado (`NoRanged`) | desativada (`NoMagic`) |
| II | somente do Ato II | habilitado, pool do Ato II | desativada (`NoMagic`) |
| III | somente do Ato III | habilitado, pool do Ato III | habilitada, pool do Ato III |
| IV | somente do Ato IV | habilitado, pool do Ato IV | habilitada, pool do Ato IV |
| V | somente do Ato V | habilitado, pool do Ato V | habilitada, pool do Ato V |
| VI | somente do Ato VI | habilitado, pool do Ato VI | habilitada, pool do Ato VI |
| VII | somente do Ato VII | habilitado, pool do Ato VII | habilitada, pool do Ato VII |

Manter loadouts explícitos para ambos os aparelhos e estáveis entre rounds.
Trocar ato ou sortear novamente somente antes da luta. Cartões de P1/P2 devem
mostrar todos os slots habilitados e o ato selecionado. Um pool vazio deve ser
informado, sem completar silenciosamente com itens de outro ato.

Antes da implementação, auditar o mapeamento item→ato e as ambiguidades de itens
especiais/múltiplas fontes. Os Atos IV–VII ainda precisam de cobertura e validação.
Não habilitar automaticamente chefes, corpos especiais ou encantamentos.

O contrato atual `MATCH_CONFIG` v3 contém oito IDs (quatro por jogador), sem
ranged. Habilitar longo alcance exige evoluir conjuntamente o payload versionado,
Python, Java, aplicação nativa, cartões e testes de compatibilidade; não basta
adicionar um seletor HTML. Atualizar diagramas e SVGs quando o fluxo for
implementado. Os diagramas atuais continuam descrevendo o runtime existente.

## Pendência paralela: HUD de vida entre rounds

Reproduzir com ambos feridos no fim do round e verificar HP real, `value`,
`hitValue`, lado mundial e época nos dois aparelhos após o reset. Só considerar
corrigido quando as barras refletirem o HP real no começo e durante o round,
inclusive em partidas consecutivas. Não alterar autoridade de dano apenas para
mascarar uma divergência visual.
