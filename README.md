# UMK3 iOS Decompiled para Chimera

Core experimental para Windows x64 baseado no [port de MaryNCRT](https://github.com/MaryNCRT/Ultimate-Mortal-Kombat-3-iOS-Decompiled) 0.8.6-beta e no IPA de iPhone 1.2.59.

Não ofereço suporte nem me responsabilizo pelo uso do código.

## Iniciar

Execute **Jogar.cmd** nesta pasta. Na instalação local de 12/12, o atalho **Jogar UMK3.cmd** ao lado do chimera.exe chama esse mesmo inicializador. Se abrir o IPA pelo menu e aparecer o aviso de conexão, feche a janela e use o inicializador. O inicializador usa somente o Chimera Nightly de 12/12/2026 (414da0c9). O projeto padrão é UMK3.chimeraProject. Para criar outro, use `Jogar.cmd -Project Treino`.

O diretório padrão é `D:\DOWNLOAD\UMK3-PC-0.8.6`. Para indicar outro diretório, use `-Source`. Ele deve conter o pacote de desenvolvimento UMK3-PC-0.8.6.zip e o IPA Ultimate_Mortal_Kombat__3_1.2.59_ios_3.0.ipa. Use `-IPA` para indicar o caminho do mesmo IPA com outro nome. A preparação verifica os hashes dos dois arquivos.

Na primeira execução o launcher do port usa Zig para compilar o jogo x64 e extrair res em work. Uma cópia local do IPA fica junto ao projeto para o Chimera encontrá-la automaticamente. A compilação é compartilhada entre projetos e é refeita quando muda a integração nativa. Cada abertura ainda carrega as texturas. Não é preciso instalar dados do Vita.

## Imagem e teclado

O padrão é OpenGL com o preset Original, 960 × 540, 16:9 e controles de toque ocultos. Use `Jogar.cmd -Renderer vulkan -Graphics enhanced` para o modo experimental com iluminação Enhanced. A transferência de imagem em Vulkan teve desempenho muito baixo nos testes. O renderizador selecionado pertence ao jogo. Confira o renderizador efetivo em game.log.

| Ação | Jogador 1 | Jogador 2 |
| --- | --- | --- |
| Movimento | W A S D | Setas |
| Socos alto e baixo | U I | Num 7 e 8 |
| Defesa | O | Num 9 |
| Chutes alto e baixo | J K | Num 4 e 5 |
| Correr e especial | L H | Num 6 e 0 |
| Confirmar e voltar | Enter e Backspace | |
| Pausa e golpes | P e M | |

## Limitações

O arquivo .chimeraCore depende de Start.ps1, Prepare.ps1, bridge.h e UMK3.lua. Abrir apenas o core pelo menu do Chimera deixa o jogo externo desconectado. O script transfere a entrada e o vídeo por memória compartilhada. O motor avança um passo de 1/60 s por apresentação. A velocidade real depende do carregamento e da GPU.

A partida e os saves do port ficam fora do miniBox. Os projetos compartilham o perfil do jogo. Rewind, branches, savestates e reprodução determinística da luta não são suportados. Os efeitos sonoros saem pelo jogo e a faixa de áudio do core fica silenciosa. A música está desativada na configuração de teste.

## Desenvolvimento

Para gerar o core use Python 3 com Pillow, a fonte Segoe UI Bold do Windows, LLVM x64 do Visual Studio 2022 Build Tools e a variável MINIBOX apontando para o [kit miniBox a6406c9c](https://github.com/ToolAssisted-run/chimera-common-minibox/tree/a6406c9cc467be74f0d9c052066a1a9fb5e469bb). Execute `python package.py`. Para testar, execute `Jogar.cmd -Test -Project Test086` em um projeto descartável. O teste envia Start do jogador 1 e HP do jogador 2, grava frames.log e captura test.png. Os arquivos do jogo ficam fora do Git.
