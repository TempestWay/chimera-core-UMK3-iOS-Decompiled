# UMK3 iOS Decompiled para Chimera

Core nativo experimental **0.8.6-native.3** para Windows x64. Baseado no [port 0.8.6 de MaryNCRT](https://github.com/MaryNCRT/Ultimate-Mortal-Kombat-3-iOS-Decompiled) e no IPA 1.2.59 de iPhone.

Não ofereço suporte nem me responsabilizo pelo uso do código.

## Criar o projeto

1. Abra o Chimera Nightly de 12/12/2026 (414da0c9) e crie um projeto novo.
2. Escolha **UMK3-iOS-Decompiled HD**, versão **0.8.6-native.3**.
3. No campo UMK3 iOS 1.2.59, selecione `Ultimate_Mortal_Kombat__3_1.2.59_ios_3.0.ipa`. O arquivo testado tem 260.154.357 bytes. Salvar o projeto junto do IPA facilita a localização na reabertura.
4. Use o TAStudio, Frame Advance, Movie e SaveState do Chimera. Os projetos da versão externa apontam para o pacote antigo. Crie um projeto novo para este core.

O motor x64 roda no miniBox. A compilação local incorpora tabelas derivadas do IPA. O jogo abre os recursos diretamente na mídia selecionada pelo projeto. Não há recompilação por projeto. Não é necessário iniciar Lua, launcher do port ou aplicativo auxiliar. A pasta legacy preserva a integração antiga para referência.

## Opções do projeto

- **Player Name** aceita até 24 caracteres. Em branco, usa PLAYER.
- **Achievements** vem desmarcado. Marque para habilitar desbloqueios e avisos de conquistas. A opção pode mudar a duração das transições do jogo.
- **Renderer** usa **software** por padrão para TAS. Escolha **opengl-hw** para usar a GPU pela ponte do Chimera. O core usa software se a ponte estiver indisponível. O OpenGL recria os recursos gráficos após restaurar o estado. A imagem pode variar entre GPUs e drivers. Mantenha o mesmo modo durante o TAS.
- **Resolution** define a resolução interna de 640 × 360 até 1920 × 1080. O padrão é 1280 × 720. **Texture Filter** oferece Bilinear e Nearest.
- **Aspect Ratio** ajusta a área do jogo dentro do vídeo 16:9. A posição dos toques pode mudar.
- **Fighter Portraits** usa as imagens pré-renderizadas do PC em PC 3D ou os retratos do IPA em Original.
- **iPad UI**, **Show Touch Controls** e **Skip Intro** controlam a interface, os botões na tela e a abertura.
- **Music** e **Sound FX and Voices** ajustam os volumes de 0 a 100%. O minimp3 (CC0) decodifica os MP3 do IPA no miniBox.

Para continuar um TAS antigo, mantenha o pacote da versão usada na gravação com o hash original. Os estados são específicos da versão e configuração.

## Controles padrão

| Ação | Jogador 1 | Jogador 2 |
| --- | --- | --- |
| Movimento | W A S D | Setas |
| Socos alto e baixo | U I | Num 7 e 8 |
| Defesa | O | Num 9 |
| Chutes alto e baixo | J K | Num 4 e 5 |
| Correr e especial | L H | Num 6 e 0 |
| Selecionar e voltar | Enter e Backspace | Socos e defesa |
| Pausa e golpes | P e M | |

Na seleção de personagem, use **Enter** no retrato e **C** para tocar em **OK**. C simula o toque em uma posição fixa. Para toques livres há o botão P1 Touch e os eixos P1 Touch X e Y. As teclas podem ser remapeadas no Chimera.

## Limitações

- Vídeo por software ou OpenGL experimental. A simulação usa 60 passos por segundo de jogo. A velocidade real depende da CPU e pode ficar bem abaixo de 60 fps. A filtragem, as transparências, o recorte de triângulos e a iluminação têm diferenças visuais em relação ao port de PC. Sem Enhanced, Vulkan ou D3D12.
- Áudio estéreo a 48 kHz. Recursos online, perfis persistentes e gravação em disco pelo jogo estão desativados. Use os estados do Chimera. O aviso de rede do miniBox pode aparecer ao iniciar.
- Os estados incluem o áudio decodificado e podem ocupar centenas de MB antes da compressão. Evite misturar estados de versões diferentes.

## Compilação e testes locais

O pacote nativo é de uso local. A compilação inclui os PNGs de “aditional textures/portraits” do port local. O binário gerado, o IPA e os dados extraídos ficam fora do Git. O arquivo em legacy é a ponte antiga.

O script usa o build x64 concluído do port em `D:\DOWNLOAD\UMK3-PC-0.8.6`, inclusive build/obj64/*.o.rsp e as tabelas C geradas, Python 3, LLVM x64 do Visual Studio 2022 Build Tools e o sysroot local da integração VCOP3. As dependências reutilizadas são os cabeçalhos do musl, o linkscript do miniBox, libc.a, objetos de inicialização e miniz 3.1.1. Consulte os caminhos no início de native/build.py. Os testes requerem o IPA na raiz deste checkout, Pillow e o Chimera de 12/12.

Execute na raiz do repositório em PowerShell com Python 3 disponível.

```powershell
python native/build.py
python native/package.py
python native/movie.py 350
python native/states.py 1550
python native/states.py 1550 --gpu
```

O pacote gerado fica em `work/n/UMK3-iOS-Decompiled.chimeraCore`. Copie-o para a pasta cores do Chimera de 12/12. O teste de Movie grava e reproduz a entrada em projetos distintos. O de estados avança quadro a quadro e compara áudio e vídeo depois de restaurar a memória do motor.

Para testar sync entre processos, use o pacote instalado idêntico ao de work/n, mantenha a cópia local do IPA na raiz do checkout e rode os comandos abaixo. O teste usa 640 × 360 e Nearest, cria UMK3-Arcade-Sync.chimeraProject em uma subpasta de work/n por hash e grava uma referência de áudio e vídeo quadro a quadro. Cada execução abre o projeto em um processo novo. O carregamento de um estado em arquivo exige posicionar o Movie no quadro correspondente.

```powershell
python native/sync.py baseline
python native/sync.py replay
python native/sync.py 1500
python native/sync.py 960
python native/sync.py baseline --gpu
python native/sync.py replay --gpu
python native/sync.py 1500 --gpu
```
