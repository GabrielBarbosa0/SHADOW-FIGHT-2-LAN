# Diagramas técnicos

Estes diagramas são derivados do
[`docs/TDD.md`](../TDD.md) e representam o estado da branch `main` no
checkpoint p217, acrescido das candidatas e correções documentadas depois dele.
Os arquivos `.mmd` são as fontes editáveis; os
`.svg` são artefatos gerados e devem ser atualizados junto com as fontes.

## O que cada diagrama mostra

### `arquitetura.mmd`

Mostra a arquitetura em quatro áreas:

1. operação no computador: navegador, API HTTP e relay UDP;
2. runtime Android de P1 e P2: lobby, transporte Java, JNI/hook nativo e Unity;
3. contratos compartilhados: protocolo SF2L e autoridade dividida;
4. ferramentas de desenvolvimento: gerador web, build, testes, instalação e
   auditoria.

As setas contínuas representam fluxo de runtime. As setas pontilhadas representam
build, teste, instalação ou observabilidade. P1 permanece o lado mundial esquerdo
e P2 o lado mundial direito nas duas instâncias.

### `fluxo-tarefa.mmd`

Diagrama de sequência de uma partida LAN completa:

- configuração e sorteio no relay;
- entrada de P1/P2 e atribuição de papéis;
- migração do endpoint quando a NAT do MuMu troca a porta UDP;
- negociação de perfil e equipamento;
- abertura da arena e barreira de início;
- controles, ações, combate e posição durante a luta;
- pausa e troca de round;
- resultado, isolamento do save e retorno ao lobby.

O fluxo deixa explícito que o relay é autoridade de sala e configuração, mas
não executa a física da luta. Cada aparelho continua dono do próprio lutador.

## Como exportar

Na raiz do repositório, com Node.js disponível:

```powershell
npx.cmd -y @mermaid-js/mermaid-cli `
  -i .\docs\diagrama\arquitetura.mmd `
  -o .\docs\diagrama\arquitetura.svg `
  -p .\docs\diagrama\puppeteer-config.json `
  -b transparent

npx.cmd -y @mermaid-js/mermaid-cli `
  -i .\docs\diagrama\fluxo-tarefa.mmd `
  -o .\docs\diagrama\fluxo-tarefa.svg `
  -p .\docs\diagrama\puppeteer-config.json `
  -b transparent
```

O `npx.cmd` é usado no Windows para não depender da política de execução de
scripts do PowerShell. O arquivo `puppeteer-config.json` aponta para a instalação
local padrão do Google Chrome e evita baixar outro navegador somente para a
exportação. Se o Chrome estiver em outro caminho, ajuste `executablePath`. O CLI
pode adicionar uma linha de comentário com a versão do Mermaid ao SVG; isso é
esperado.

## Regra de manutenção

Uma alteração que modifique componentes, limites de responsabilidade, ordem dos
handshakes, autoridade ou ciclo de vida deve atualizar o TDD e os dois diagramas
no mesmo checkpoint. Alterações meramente visuais não exigem mudar os diagramas.
