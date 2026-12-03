# Documentação técnica

Esta pasta reúne a documentação transversal do projeto. O código, os testes e a
documentação formam um único checkpoint: uma mudança não está concluída enquanto
o resultado dos testes e as decisões decorrentes não estiverem registrados.

## Fontes principais

- [`TDD.md`](TDD.md): arquitetura, contratos, decisões, estado funcional,
  riscos e pendências do projeto;
- [`INTERNET-MULTIPLAYER-PLAN.md`](INTERNET-MULTIPLAYER-PLAN.md): planejamento
  da evolução do relay LAN para uma alpha experimental pela internet;
- [`diagrama/arquitetura.mmd`](diagrama/arquitetura.mmd): arquitetura editável;
- [`diagrama/fluxo-tarefa.mmd`](diagrama/fluxo-tarefa.mmd): fluxo editável de
  uma partida LAN;
- [`diagrama/README.md`](diagrama/README.md): interpretação e geração dos SVGs;
- [`../lan-multiplayer/docs`](../lan-multiplayer/docs/): diário detalhado de
  engenharia reversa, protótipos e evidências.

## Regra obrigatória após testes

Depois de qualquer teste automatizado ou manual que produza informação nova:

1. registrar build, commit, ambiente e configuração relevantes;
2. registrar o que foi testado e o resultado observado;
3. distinguir claramente confirmação, regressão, hipótese e item não testado;
4. atualizar o estado funcional e as pendências no `TDD.md`;
5. atualizar o documento específico do subsistema ou protótipo;
6. atualizar os diagramas quando arquitetura, fluxo, autoridade ou ciclo de vida
   tiverem mudado;
7. registrar evidências reproduzíveis sem versionar APK, save, dumps ou conteúdo
   proprietário;
8. manter o gate manual como pendente enquanto não houver validação real.

Mesmo um teste reprovado deve ser documentado quando ele elimina uma hipótese,
revela uma regressão ou muda a próxima decisão técnica. Um resultado não deve ser
apresentado como estável apenas porque a build compilou ou os testes unitários
passaram.

## Conteúdo mínimo de um registro de teste

```text
Data e ambiente:
Commit e APK/SHA-256:
Configuração do relay/build:
Cenário executado:
Resultado esperado:
Resultado observado:
Logs/evidências:
Decisão tomada:
Pendências e próximo gate:
```

## Disciplina de atualização

- documentação deve ser atualizada na mesma mudança que consolida o aprendizado;
- o cabeçalho do TDD deve apontar para o checkpoint realmente documentado;
- documentos históricos não devem ser reescritos para esconder tentativas
  reprovadas; deve-se acrescentar a correção ou supersessão;
- README não substitui TDD, e TDD não substitui evidência detalhada do protótipo;
- links e SVGs devem ser regenerados e validados depois de mover ou renomear
  documentação.
