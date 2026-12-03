# Plano de evolução para multiplayer pela internet

**Status:** planejamento; nenhuma infraestrutura pública foi implantada.  
**Base técnica:** modo Duelo LAN, relay UDP e protocolo atualmente versionados.  
**Primeiro marco pretendido:** alpha experimental privada em uma única região.

## 1. Visão

Evoluir o modo Duelo LAN para permitir que dois jogadores em redes diferentes
criem uma sala, descubram um relay público e concluam uma partida pela internet.
O trabalho deve reaproveitar o protocolo, a separação de papéis e o relay já
validados localmente, sem remover ou tornar o modo LAN dependente da nuvem.

A solução terá dois planos separados:

- **plano de controle:** site, autenticação opcional, criação de sala, presença,
  matchmaking, configuração e descoberta do relay;
- **plano de combate:** pacotes de baixa latência entre os APKs e um relay
  público dedicado.

Firebase ou GitHub Pages não substituirão o relay. Eles hospedarão o frontend e,
no caso do Firebase, poderão coordenar as salas. O fluxo de golpes, ações,
posição e combate não deve ser gravado em banco de dados a cada frame.

## 2. Objetivos da alpha

1. Criar uma sala privada e obter um código curto.
2. Permitir que P1 e P2 entrem a partir de redes distintas.
3. Entregar aos dois clientes o mesmo endpoint público e um token efêmero.
4. Executar uma luta completa usando o relay pela internet.
5. Preservar rounds, vida, equipamentos, resultado e isolamento do save.
6. Medir ping, perda, jitter, desconexões e duração da sessão.
7. Manter o modo LAN existente disponível como fallback.
8. Encerrar a sala e invalidar suas credenciais ao final ou por expiração.

## 3. Fora do escopo inicial

- servidor autoritativo que simula integralmente a física do jogo;
- matchmaking ranqueado, ranking global ou temporadas;
- espectador, torneios e salas com mais de dois jogadores;
- migração imediata do transporte UDP para WebSocket;
- ativação de magia, arma de longo alcance ou encantamentos no equipamento
  aleatório;
- publicação aberta antes de resolver as pendências atuais de sincronização,
  isolamento de conquistas e efeitos de encantamento;
- distribuição de APK, saves ou recursos proprietários por GitHub Pages,
  Firebase ou pelo servidor público.

## 4. Arquitetura proposta

```text
┌────────────────────────────────────────────────────────────┐
│ GitHub Pages ou Firebase Hosting                           │
│ Site, documentação, criação/entrada de sala e diagnóstico  │
└─────────────────────────────┬──────────────────────────────┘
                              │ HTTPS
┌─────────────────────────────▼──────────────────────────────┐
│ Plano de controle                                           │
│ Firebase Auth + Realtime Database/Firestore + API mínima   │
│ Sala, presença, versão, região, endpoint e tokens efêmeros  │
└─────────────────────────────┬──────────────────────────────┘
                              │ descoberta/autorização
┌─────────────────────────────▼──────────────────────────────┐
│ Relay público em VM/VPS                                    │
│ UDP do combate + métricas + expiração de sessão            │
└──────────────────────┬───────────────────┬─────────────────┘
                       │ UDP               │ UDP
                  ┌────▼────┐         ┌────▼────┐
                  │ APK P1  │         │ APK P2  │
                  └─────────┘         └─────────┘
```

### 4.1 Frontend

O frontend pode ser publicado no GitHub Pages ou no Firebase Hosting. Ambos são
adequados para HTML, CSS e JavaScript estáticos. O frontend nunca deve conter
chaves administrativas, credenciais do relay ou segredos capazes de assinar
tokens.

Responsabilidades:

- criar e entrar em sala;
- mostrar região, estado dos jogadores, versão exigida e latência;
- exibir instruções de conexão e diagnóstico;
- permitir encerrar uma sala criada pelo operador;
- apresentar a natureza experimental e a política de coleta de telemetria.

### 4.2 Firebase como plano de controle

O Firebase poderá armazenar somente estado de baixa frequência:

- código e identificador interno da sala;
- criador, participantes e presença;
- protocolo/build compatível;
- região e endpoint atribuído;
- estado `waiting`, `ready`, `fighting`, `finished` ou `expired`;
- timestamps, expiração e resultado resumido;
- métricas agregadas sem conteúdo do save.

Estrutura conceitual, ainda não definitiva:

```json
{
  "rooms": {
    "ROOM_ID": {
      "code": "SF2L",
      "state": "waiting",
      "protocolVersion": 1,
      "build": "p217+",
      "region": "southamerica-east1",
      "relay": {
        "host": "relay.example.org",
        "port": 24190
      },
      "players": {
        "p1": { "state": "ready" },
        "p2": { "state": "joining" }
      },
      "expiresAt": 0
    }
  }
}
```

As regras do Firebase devem impedir listagem pública de salas, escrita em sala
alheia e alteração arbitrária de endpoint, versão ou resultado.

### 4.3 Relay público

Para a primeira alpha, o relay deve rodar em uma VM/VPS com endereço público e
porta UDP explícita. Isso preserva o transporte atual e reduz o número de
variáveis novas. Uma região brasileira ou sul-americana deve ser escolhida para
o primeiro ensaio, com os dois jogadores usando o mesmo relay.

Responsabilidades adicionais em relação ao relay local:

- validar `room_id`, papel, versão e token antes de aceitar tráfego de combate;
- vincular cada sessão a exatamente P1 e P2;
- rejeitar pacotes fora da sessão, duplicados ou incompatíveis;
- aplicar limite de pacotes e tamanho por origem/sala;
- expirar salas abandonadas e liberar recursos;
- registrar métricas operacionais sem registrar dados do save;
- permitir desligamento e rollback sem afetar o modo LAN.

Cloud Run poderá ser reavaliado se o protocolo migrar para WebSocket. Na forma
atual, uma VM/VPS é preferida porque o combate usa UDP e precisa de sessão
estável de baixa latência. WebSockets no Cloud Run estão sujeitos a timeout de
requisição, reconexão e afinidade de sessão apenas por melhor esforço.

## 5. Mudanças necessárias no protocolo

O protocolo de combate não deve depender apenas de endereço IP e código curto.
Antes do primeiro pacote jogável, será necessário negociar:

- `protocol_version` e `build_id`;
- `room_id` interno não adivinhável;
- papel solicitado (`p1` ou `p2`);
- token efêmero assinado e sua expiração;
- nonce de sessão e contador monotônico;
- região/identidade do relay;
- capacidades negociadas;
- configuração autoritativa da sala, incluindo equipamentos.

O código curto é apenas uma experiência de usuário. Ele não pode funcionar como
segredo ou autenticação. Pacotes importantes deverão possuir integridade,
proteção contra replay e limites claros de sequência/época.

## 6. Segurança e privacidade

Antes de uma alpha pública:

1. tokens de sala devem ser curtos, efêmeros e vinculados ao papel;
2. nenhum segredo administrativo pode estar no JavaScript ou APK;
3. o relay deve rejeitar tráfego anterior à autenticação da sessão;
4. criação de salas e tentativas de entrada devem possuir rate limit;
5. logs devem omitir save, identificadores persistentes do aparelho e payloads
   que não sejam necessários ao diagnóstico;
6. endpoints administrativos devem usar HTTPS e autenticação separada;
7. dependências e imagens do servidor devem ser fixadas por versão;
8. regras do Firebase devem ser testadas no emulador antes do deploy;
9. custos e cotas devem possuir alertas para evitar abuso;
10. o projeto não deve hospedar nem redistribuir conteúdo proprietário do jogo.

O cliente continuará parcialmente confiável na primeira alpha. Portanto, esse
marco comprova conectividade e estabilidade, não resistência completa a trapaça.

## 7. Fases de implementação

### Fase 0 — estabilizar a base LAN

- resolver ou isolar conquistas obtidas durante o duelo;
- impedir todos os efeitos de encantamento, incluindo os casos observados de
  Frenesi na arma e Shielding na armadura;
- concluir os gates de HUD, rounds consecutivos e teardown;
- validar o inventário antes de ampliar a allowlist aleatória;
- congelar uma versão de protocolo e uma build-base reproduzível.

**Saída:** duas partidas LAN consecutivas sem divergência crítica nem mutação do
save.

### Fase 1 — relay público controlado

- empacotar o relay para execução sem interface gráfica;
- externalizar bind, porta, limites, logs e expiração por configuração;
- implantar uma única VM/VPS;
- executar o relay com firewall restrito às portas necessárias;
- conectar manualmente dois clientes por IP público, sem Firebase.

**Saída:** uma luta completa entre duas redes distintas, com logs e métricas.

### Fase 2 — identidade de sessão

- acrescentar `room_id`, tokens efêmeros, nonce, versão e papel ao handshake;
- bloquear tráfego não autenticado ou de build incompatível;
- implementar expiração, encerramento e limpeza idempotente;
- adicionar testes de replay, token inválido e terceiro participante.

**Saída:** somente os dois clientes autorizados conseguem usar uma sala.

### Fase 3 — plano de controle Firebase

- criar projeto e ambientes separados de desenvolvimento/alpha;
- implementar autenticação mínima ou acesso anônimo controlado;
- modelar salas, presença, expiração e atribuição de relay;
- criar regras de segurança e testes no Emulator Suite;
- criar uma API confiável para emitir tokens sem expor segredos.

**Saída:** criar/entrar em sala entrega endpoint e credenciais válidas.

### Fase 4 — frontend público experimental

- adaptar o design web atual do relay;
- publicar em GitHub Pages ou Firebase Hosting;
- integrar criação, entrada, estado e diagnóstico da sala;
- documentar instalação, privacidade, limitações e recuperação;
- ativar deploy automatizado com ambiente de preview.

**Saída:** operador consegue coordenar uma luta sem editar IP ou configuração
manualmente.

### Fase 5 — alpha privada

- limitar participantes e regiões;
- ativar alertas de custo, disponibilidade e abuso;
- executar matriz de latência, perda, troca de round e reconexão;
- coletar métricas agregadas e relatos reproduzíveis;
- manter botão/configuração para retornar ao relay LAN.

**Saída:** taxa de conclusão e limites conhecidos suficientes para decidir entre
continuar com UDP ou migrar o transporte.

### Fase 6 — evolução para multiplayer público

- múltiplas regiões e seleção por latência;
- matchmaking e fila;
- recuperação após desconexão curta;
- escalabilidade horizontal e estado compartilhado;
- proteção contra manipulação, spam e abuso;
- estratégia para atualização obrigatória de protocolo/build.

Esta fase só começa depois que a alpha privada comprovar estabilidade e custo.

## 8. Matriz mínima de testes da alpha

| Área | Cenários obrigatórios |
| --- | --- |
| Rede | Wi-Fi diferentes, fibra × 4G/5G, NAT comum, perda e jitter simulados |
| Sala | código inválido, cheia, expirada, versão incompatível e terceiro cliente |
| Sessão | entrada invertida, duplicada, reconexão e abandono antes da luta |
| Combate | golpes, `CRITICAL`, knockback, parede, pausa, timeout e KO |
| Round | ferimento no fim, reset de HUD, troca de lado e três rounds |
| Equipamento | loadouts diferentes, mesmos IDs nas duas telas e zero encantamentos |
| Persistência | diff do save antes/depois, moedas, conquistas e estatísticas |
| Segurança | token vencido, replay, pacote malformado, flood e sala adivinhada |
| Operação | reinício do relay, expiração, logs, alertas e rollback para LAN |

## 9. Critérios de aceite da primeira alpha

- dois jogadores em redes distintas entram pela mesma sala;
- nenhuma configuração manual de encaminhamento de porta é exigida do jogador;
- os dois clientes validam a mesma build, protocolo e configuração;
- uma partida completa termina com vencedor idêntico nas duas telas;
- equipamento, vida, rounds, posição e terminal permanecem convergentes;
- nenhum encantamento, conquista ou alteração indevida do save ocorre;
- perda e latência são registradas e apresentadas no diagnóstico;
- desconexão encerra ou recupera a sessão de maneira determinística;
- sala e tokens expiram sem intervenção manual;
- o modo LAN continua funcionando sem Firebase e sem internet.

## 10. Observabilidade e operação

Métricas mínimas por sala:

- região, build e protocolo;
- jogadores conectados e duração da sessão;
- ping, jitter, perda, duplicatas e pacotes descartados;
- transições de lobby, luta, round e terminal;
- motivo de desconexão e encerramento;
- consumo de CPU, memória, rede e custo estimado do relay.

Logs devem possuir `room_id` interno, timestamps e eventos estruturados. Tokens,
IPs completos, conteúdo do save e payloads sensíveis não devem ser expostos no
frontend nem mantidos além do necessário.

## 11. Custo e implantação

A primeira alpha deve usar uma única instância pequena, orçamento limitado e
alertas de custo. O serviço não deve escalar automaticamente sem limite. Antes
de abrir novos relays, devem ser medidos consumo por partida, banda por jogador,
conexões simultâneas e custo por hora ativa.

Ambientes recomendados:

- `local`: relay atual e emuladores;
- `dev`: Firebase Emulator Suite e relay local;
- `alpha`: frontend público experimental, Firebase isolado e uma VM/VPS;
- `production`: inexistente até aprovação formal dos gates da alpha.

## 12. Rollback

- a seleção entre relay LAN e internet deve ser explícita e independente;
- falha do Firebase não pode impedir criação de sala LAN;
- cliente incompatível deve falhar antes de iniciar a luta;
- deploy do frontend deve permitir retorno à versão anterior;
- relay público deve poder ser drenado, impedindo novas salas enquanto partidas
  existentes terminam;
- mudanças de protocolo exigem compatibilidade declarada ou atualização
  obrigatória, nunca interpretação silenciosa.

## 13. Decisões pendentes

1. GitHub Pages ou Firebase Hosting como endereço oficial da alpha?
2. Realtime Database ou Firestore para o estado de sala?
3. Firebase Authentication anônima, conta explícita ou convite fechado?
4. Google Compute Engine, outro VPS ou provedor regional para o primeiro relay?
5. Qual latência, jitter e perda máximos ainda produzem uma partida aceitável?
6. O cliente consultará a API diretamente ou receberá configuração pelo relay
   local/web?
7. Quais métricas poderão ser coletadas com consentimento na alpha?
8. Em que ponto o protocolo UDP atual deixa de ser suficiente?

Essas escolhas devem ser registradas no TDD quando forem aprovadas. Nenhuma delas
deve ser inferida como implementada apenas por constar neste plano.

## 14. Referências de plataforma

- [GitHub Pages — hospedagem estática](https://docs.github.com/en/pages/getting-started-with-github-pages/what-is-github-pages)
- [Firebase Hosting](https://firebase.google.com/docs/hosting/)
- [Firebase Realtime Database](https://firebase.google.com/products/realtime-database)
- [WebSockets no Cloud Run](https://docs.cloud.google.com/run/docs/triggering/websockets)
- [Afinidade de sessão no Cloud Run](https://docs.cloud.google.com/run/docs/configuring/session-affinity)

