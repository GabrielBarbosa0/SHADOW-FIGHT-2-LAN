# AGENTS.md

Instruções operacionais para qualquer IA ou agente que trabalhe neste
repositório.

## 1. Leia antes de alterar

Antes de implementar, diagnosticar, gerar build ou testar:

1. leia [`docs/TDD.md`](docs/TDD.md) por completo;
2. leia a política em [`docs/README.md`](docs/README.md);
3. leia o documento específico relacionado em
   [`lan-multiplayer/docs`](lan-multiplayer/docs/);
4. confira `git status` e preserve alterações existentes do usuário;
5. confirme no cabeçalho do TDD qual commit/protótipo está documentado.

O código do commit atual é a fonte normativa. Depois dele, a precedência é TDD,
documento específico mais recente, README e documentos históricos. Não trate um
experimento antigo como arquitetura atual.

## 2. Objetivo e escopo

O foco principal é o multiplayer LAN de Shadow Fight 2: Definitive Edition
2.41.9 para Android ARM64. O projeto combina:

- hook IL2CPP ARM64 em C;
- bridge Android em Java;
- protocolo e relay em Python;
- interface web do relay;
- scripts PowerShell de build/repack;
- laboratórios visuais, testes, instalador MuMu e ferramentas de save.

O `save-manager` é auxiliar. Não misture mudanças de save, laboratório visual e
runtime LAN sem necessidade técnica explícita.

## 3. Invariantes que não podem regredir

- nunca sobrescrever o APK original;
- nunca editar ou restaurar silenciosamente o `users.xml` do usuário;
- Duelo original e arena LAN permanecem separados;
- sem sessão LAN, o jogo original deve conservar seu comportamento;
- P1 é o lado mundial esquerdo e P2 o direito nas duas telas;
- cada jogador é autoridade do próprio controle, ação e estado de combate;
- eventos retransmitidos são idempotentes e não podem gerar eco;
- o relay é autoridade de sala/configuração, não servidor de física;
- loadouts são explícitos, iguais nas duas telas e estáveis durante os rounds;
- magia, ranged, chefes, corpos especiais e encantamentos ficam fora do catálogo
  aleatório inicial;
- a luta LAN não deve conceder moedas, experiência, estatísticas ou conquistas;
- perfis LAN são transitórios; o save persistente nunca é destino de escrita.

Consulte a lista completa em `docs/TDD.md` antes de mudar protocolo, autoridade,
equipamento, round, resultado ou persistência.

## 4. Segurança de arquivos e dispositivos

- `game/`, `dist/`, `build/`, `tmp/`, `backups/` e dumps locais podem conter
  artefatos grandes ou proprietários; não os versione;
- não publique APK, save, recursos do jogo ou dumps IL2CPP;
- use áreas temporárias dedicadas, nunca a raiz do repositório;
- não apague backups nem builds sem pedido explícito e verificação do alvo;
- uma build sempre usa cópia e saída nova;
- não instale APK automaticamente só porque ele foi gerado;
- instalação exige pedido explícito do usuário;
- o instalador MuMu só pode atingir `emulator-5554` e `emulator-5556`;
- nunca escolha um telefone físico conectado por ADB sem autorização explícita.

## 5. Compatibilidade e protocolo

O protocolo possui implementações correspondentes em Python e Java. Qualquer
mudança em envelope, payload, tipo, intervalo ou validação deve atualizar:

- `lan-multiplayer/lan_bridge/protocol.py`;
- `lan-multiplayer/lan_bridge/android/src/com/sf2/lan/LanTransport.java`;
- classes auxiliares de payload;
- relay, quando aplicável;
- testes de ida e volta e rejeição;
- `docs/TDD.md` e `lan-multiplayer/docs/LAN-PROTOCOL.md`.

Não reutilize ID de pacote com outra semântica. Mudanças incompatíveis exigem
versão explícita. Mantenha telemetria separada de estado autoritativo e eventos
cosméticos separados de aplicação de dano.

## 6. Código nativo e build

- os RVAs e layouts são específicos do APK aceito; não generalize sem evidência;
- preserve barreiras de escrita ao trocar referências gerenciadas IL2CPP;
- não modifique perfis persistentes para obter um efeito visual temporário;
- flags nativas experimentais devem ser registradas junto da build;
- bridge Java e `.so` devem vir da mesma árvore quando o contrato JNI mudar;
- uma compilação bem-sucedida não transforma uma candidata em checkpoint;
- registre base, commit, flags, nome do APK e SHA-256 de toda candidata relevante.

O script de build completa valida o APK original. Não remova essa validação nem
reduza as garantias de assinatura, alinhamento ou preservação da base.

## 7. Testes

Execute a suíte Python a partir de `lan-multiplayer`:

```powershell
python -m unittest discover -s tests -v
```

Também execute os testes nativos pertinentes quando alterar headers ou estado do
hook. Valide assinatura APK e símbolos JNI quando houver mudança de empacotamento.

Testes manuais em MuMu continuam obrigatórios para gameplay, HUD, equipamento,
movimentação, troca de round, resultado e isolamento do save. Automação de ataque
deve ser lenta e limitada: no máximo três golpes com aproximadamente 1,5 s entre
eles. Não use spam de ataques.

Não declare como validado aquilo que foi apenas compilado, inspecionado
estaticamente ou coberto por teste unitário.

## 8. Documentação obrigatória depois de testes

Todo teste que produza aprendizado deve atualizar a documentação antes do
encerramento do trabalho, inclusive se for reprovado ou inconclusivo.

Registre:

- data, ambiente, commit, protótipo e SHA-256;
- configuração e flags relevantes;
- cenário, expectativa e resultado observado;
- logs/evidências;
- decisão confirmada ou hipótese descartada;
- regressões e pendências;
- próximo gate manual.

Atualize sempre:

1. o documento específico em `lan-multiplayer/docs`;
2. o estado funcional, riscos e pendências em `docs/TDD.md`;
3. `docs/diagrama/*.mmd` e os SVGs quando arquitetura, fluxo, autoridade ou
   ciclo de vida mudarem;
4. README quando comandos, estrutura ou uso público mudarem.

Não reescreva o histórico para esconder tentativa reprovada. Acrescente a
correção e indique qual hipótese ou protótipo foi superado.

## 9. Diagramas

As fontes ficam em `docs/diagrama`. Depois de editar, regenere os SVGs conforme
[`docs/diagrama/README.md`](docs/diagrama/README.md) e valide visualmente e como
XML. Fonte `.mmd` e SVG devem permanecer sincronizados.

## 10. Git e checkpoints

- não descarte nem sobrescreva alterações do usuário;
- não use `git reset --hard`, `git checkout --` ou limpeza destrutiva;
- não faça commit sem pedido explícito do usuário;
- um commit de checkpoint deve descrever o estado realmente validado;
- se ainda houver gate manual, documente a saída como candidata, não estável;
- mantenha mudanças de diagnóstico reversíveis e isoladas.

## 11. Dívidas conhecidas no checkpoint documentado

Consulte o TDD para o estado mais recente. No p217, permanecem explicitamente
abertos:

- conquista `CUIDADOSO` ainda pode ser concedida;
- efeitos de encantamento ainda podem aparecer; Frenesi na arma e Shielding na
  armadura já foram observados;
- W.O. por perda abrupta de processo/rede ainda não está concluído;
- reset visual da HUD do p217 ainda possui gate manual documentado;
- normalização real dos atributos dos equipamentos por nível não foi comprovada.

Não declare isolamento completo enquanto essas ocorrências não forem reproduzidas,
corrigidas e auditadas contra o save.

