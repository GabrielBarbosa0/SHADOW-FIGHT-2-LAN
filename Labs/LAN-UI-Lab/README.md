# Shadow Fight 2 LAN — Laboratório de Interface

Protótipo visual independente para reconstruir e aprovar a interface LAN antes
de alterar, recompilar e reinstalar o APK.

## Executar

No Windows, abra `ABRIR-LAB.bat` ou abra `index.html` diretamente no navegador.
Não é necessário compilar o jogo.

## Base visual

- `images/dojo.png` representa os estados de espera e conexão;
- `images/duel.png` aparece no estado de início da luta;
- a fonte local `assets/fonts/sakkal-majalla-bold.ttf` é usada em toda a interface;
- modal e componentes são construídos com HTML e CSS;
- os ícones são SVGs vetoriais da biblioteca Lucide, carregada pela internet;
- o botão circular utiliza explicitamente o ícone `network`;
- o relay representa a sala e define o primeiro jogador como host;
- não existe uma ação separada para criar sala;
- o código da sala tem exatamente quatro caracteres, usando apenas `A-Z` e `0-9`;
- as ações disponíveis são entrar, iniciar a luta e sair da sala.
- o botão flutuante LAN usa metade do tamanho adotado na primeira versão do lab;
- durante uma luta, endereço do relay, código da sala e porta permanecem visíveis,
  porém bloqueados e com opacidade reduzida;
- a interface real deve impedir a abertura do modal durante a luta quando isso
  não prejudicar o fluxo de pausa/abandono; o laboratório ainda permite abri-lo
  para inspecionar visualmente o estado bloqueado.

É necessário acesso à internet para carregar os ícones SVG da Lucide. Se a
conexão estiver indisponível, a estrutura da interface continua funcionando,
mas os ícones não serão exibidos.

## Fluxo de trabalho

1. Edite `styles.css` para mudar o visual e as dimensões.
2. Edite `index.html` para mudar a estrutura.
3. Edite `app.js` para mudar os estados simulados.
4. Atualize a página com `Ctrl+R` para ver o resultado imediatamente.

## Limite

O laboratório não abre sockets, não conecta aparelhos e não inicia luta real.
Ele serve apenas para validar a interface antes de portar o desenho aprovado
para os componentes Android do módulo LAN.
