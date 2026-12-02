/*======================= PLATAFORMA (PC x CELULAR) =======================
 * No Android o jogo roda como NativeActivity (raylib PLATFORM_ANDROID):
 *  - arquivos de dados (mural/caderneta) vão para a pasta interna do app;
 *  - não existe tela cheia/janela, ESC e teclado físico: tem botão "Voltar" e teclado na tela.
 * Para testar o teclado na tela no PC, compile com -DTRUCO_TECLADO. */
#ifndef plataforma_h
#define plataforma_h
#include <stdio.h>

#if defined(PLATFORM_ANDROID) || defined(__ANDROID__)
  #define TRUCO_ANDROID 1
  #include <android_native_app_glue.h>
  extern struct android_app *GetAndroidApp(void);
#endif

#ifdef __EMSCRIPTEN__
  #define TRUCO_WEB 1 /* navegador (iPhone, Android, PC): compilado com emscripten */
  #include <emscripten.h>
#endif

#ifdef TRUCO_ANDROID
  #include <android/native_window.h>
  /* A raylib 5.5 não reage ao giro da tela no Android: ela fixa o tamanho lógico em InitWindow e
   * só estica a imagem. Por isso o jogo abre com InitWindow(0,0) (tamanho real da tela) e, a cada
   * frame, nós mesmos ajustamos a área de desenho da tela usando o rlgl. */
  #include "rlgl.h"
#endif

#if defined(TRUCO_ANDROID) || defined(TRUCO_TECLADO) || defined(TRUCO_WEB)
  #define TRUCO_TOQUE 1 /* tela de toque: teclado virtual e botão Voltar */
#endif

/* Código secreto (cima cima baixo baixo na tela de cadastro): enquanto ligado, o jogo NÃO salva nada
 * (nem caderneta nem mural), porque os jogadores "jogador1..4" são temporários. Desliga ao voltar ao menu. */
static int ui_pular_cadastro = 0;

/* Caminho de um arquivo de dados que o jogo LÊ E ESCREVE (mural.txt, caderneta.txt) */
static const char *est_dados(const char *nome) {
    static char cam[600];
#ifdef TRUCO_ANDROID
    snprintf(cam, sizeof cam, "%s/%s", GetAndroidApp()->activity->internalDataPath, nome);
#elif defined(TRUCO_WEB)
    snprintf(cam, sizeof cam, "/dados/%s", nome); /* pasta guardada no navegador (IndexedDB): sobrevive a recarregar a página */
#else
    snprintf(cam, sizeof cam, "%s", nome);
#endif
    return cam;
}

/* Depois de gravar mural.txt / caderneta.txt: no navegador, manda os arquivos para o armazenamento do navegador. */
#ifdef TRUCO_WEB
EM_JS(void, est_dados_salvos, (void), {
    try {
        var fs = (typeof FS !== 'undefined') ? FS : Module.FS;
        if (Module.dadosPronto && fs) fs.syncfs(false, function (e) { if (e) console.warn('syncfs', e); });
    } catch (e) { console.warn(e); }
});
#else
#define est_dados_salvos() ((void)0)
#endif
#endif
