# Truco — versão Android (APK)

Projeto Android Studio (Gradle + CMake + raylib 5.5 como NativeActivity). **Não foi testado em um celular/emulador
por quem gerou o projeto** — se aparecer erro na compilação, copie a mensagem e peça o ajuste.

## O que você precisa (no PC, uma vez)
1. **Android Studio** (developer.android.com/studio).
2. Dentro dele: *Settings > Languages & Frameworks > Android SDK > SDK Tools* → marque **NDK (Side by side)** e **CMake** → Apply.
3. Internet na primeira compilação (o CMake baixa a raylib do GitHub; o Gradle baixa o Android Gradle Plugin).

## Gerar o APK
1. Android Studio → **File > Open** → escolha esta pasta (`truco_android`). Espere o "Gradle sync" terminar
   (se pedir para baixar o Gradle/atualizar o plugin, aceite).
2. Menu **Build > Build Bundle(s) / APK(s) > Build APK(s)**.
3. O arquivo fica em `app/build/outputs/apk/debug/app-debug.apk` (uns 90 MB, por causa das músicas).

Pelo terminal (se você tiver o Gradle): `gradle assembleDebug`.

> **Sem Android Studio:** veja `LEIAME_GITHUB.md` (o GitHub compila o APK para você).

## Instalar no celular
- **Com cabo:** ative *Opções do desenvolvedor > Depuração USB*, ligue o celular e clique **Run ▶** no Android Studio.
- **Sem cabo:** mande o `app-debug.apk` para o celular (Drive, cabo, etc.), abra o arquivo e permita
  "instalar apps desconhecidos" quando o Android pedir. Cada amigo faz o mesmo.

## Como se joga no celular
- Tudo é por toque: toque nos botões, **arraste as cartas** até a mesa, toque em TRUCO / ROUBAR.
- **ROUBAR:** toque na tela quando a agulha estiver na zona amarela.
- O botão **Voltar** (canto superior direito, no lugar de "Tela cheia") faz o que o ESC fazia: abre a pausa durante a
  partida e volta à página inicial nas outras telas. O botão de voltar do Android também funciona.
- **Nomes:** ao tocar na caixa do nome aparece um teclado na tela (com acentos). Toque em **OK** para escolher o personagem.
- O jogo fica em tela cheia e gira junto com o celular. **O layout muda**: deitado, os painéis ficam na coluna da esquerda; em pé, eles sobem para o topo, a mesa fica no meio, as cartas embaixo e os botões ROUBAR/TRUCO lado a lado na base.
- O mural e a caderneta ficam salvos na memória do app.

## Pastas
- `app/src/main/cpp/jogo/` — o código C do jogo (o mesmo do PC; `plataforma.h` cuida das diferenças).
- `app/src/main/assets/` — músicas, fundos, imagens, fontes e personagens (cada pasta de músicas/fundos tem um `lista.txt`
  com os nomes dos arquivos: **se adicionar/remover música ou fundo, edite o `lista.txt`**).
- Para diminuir o APK, apague músicas de `assets/musicas` (e do `lista.txt`).

## Se der erro
- *"NDK not configured" / "CMake not found"*: instale NDK e CMake (passo 2).
- *Erro de link falando de `android_native_app_glue` duplicado*: em `app/src/main/cpp/CMakeLists.txt`, apague
  `${GLUE}/android_native_app_glue.c` da linha `add_library`.
- *Tela preta ao abrir*: veja o Logcat (filtro `raylib`) e mande as linhas.
