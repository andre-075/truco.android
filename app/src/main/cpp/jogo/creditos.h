/*======================= CRÉDITOS (VÍDEO) =======================
 * A raylib não sabe tocar vídeo. Então o vídeo dos créditos foi convertido em dois arquivos:
 *
 *   creditos/video.dat  -> todos os quadros em JPEG dentro de UM arquivo só, com um índice no começo
 *   creditos/som.ogg    -> a trilha sonora do vídeo
 *
 * Quem manda no tempo é o som: a cada frame o jogo olha em que segundo o áudio está e mostra o quadro
 * daquele instante. Assim a imagem nunca descola do som, mesmo num computador mais lento (ele só pula
 * alguns quadros). Um quadro de 960x540 leva ~2 ms para ser aberto, bem menos que os ~41 ms de cada
 * quadro a 24 por segundo.
 *
 * Formato do video.dat (todos os números são inteiros de 4 bytes, little-endian):
 *   "TRVD" | versão | largura | altura | fps*1000 | n | deslocamento[n+1] | os n JPEGs em sequência
 * O deslocamento[i] diz onde o quadro i começa dentro do arquivo; o tamanho dele é
 * deslocamento[i+1] - deslocamento[i]. O último valor é o tamanho total do arquivo.
 *
 * ESC (ou o botão "Voltar", no celular) fecha os créditos e volta para a página inicial.
 */
#ifndef creditos_h
#define creditos_h
#include <string.h>
#include "raylib.h"
#include "estetica.h"

#define CRED_ARQ_VIDEO "creditos/video.dat"
#define CRED_ARQ_SOM   "creditos/som.ogg"

/* lê um inteiro de 4 bytes (little-endian) de dentro do arquivo, sem depender do alinhamento */
static unsigned int cred_u32(const unsigned char *d) {
    return (unsigned int)d[0] | ((unsigned int)d[1] << 8) | ((unsigned int)d[2] << 16) | ((unsigned int)d[3] << 24);
}

/* Tela de recados quando não há vídeo (pasta creditos/ faltando). Fecha no ESC. */
static void cred_sem_video(void) {
    while (1) {
        est_begin();
        Rectangle p = EST_RETRATO ? (Rectangle){(EST_LARGURA - 560) / 2.0f, (EST_ALTURA - 300) / 2.0f, 560, 300}
                                  : (Rectangle){(EST_LARGURA - 700) / 2.0f, (EST_ALTURA - 280) / 2.0f, 700, 280};
        est_painel(p);
        est_texto_neg_centro("Créditos", p.x + p.width / 2, p.y + 30, 40, EST_AMARELO);
        est_texto_centro("O vídeo dos créditos não foi encontrado.", p.x + p.width / 2, p.y + 110, 22, EST_CREME);
        est_texto_centro("Ele fica em creditos/video.dat e creditos/som.ogg,", p.x + p.width / 2, p.y + 146, 20, EST_CINZA);
        est_texto_centro("junto do executável do jogo.", p.x + p.width / 2, p.y + 174, 20, EST_CINZA);
        int sair = est_botao((Rectangle){p.x + p.width / 2 - 110, p.y + p.height - 70, 220, 48}, "Voltar", 22, EST_VERDE);
        est_end();
        if (sair || ui_esc_sair()) return;
    }
}

/* Mostra o vídeo dos créditos do começo ao fim (ou até o jogador apertar ESC). */
static void ui_creditos(void) {
    ui_esc_pedido = 0; /* um ESC antigo não pode fechar a tela antes de ela aparecer */

    int tam = 0;
    unsigned char *dados = LoadFileData(CRED_ARQ_VIDEO, &tam);
    if (!dados || tam < 24 || memcmp(dados, "TRVD", 4) != 0) {
        if (dados) UnloadFileData(dados);
        cred_sem_video();
        return;
    }
    unsigned int larg = cred_u32(dados + 8), alt = cred_u32(dados + 12);
    float fps = cred_u32(dados + 16) / 1000.0f;
    int n = (int)cred_u32(dados + 20);
    const unsigned char *desl = dados + 24;                 /* n+1 deslocamentos */
    if (n <= 0 || larg == 0 || alt == 0 || fps <= 0 || 24 + (n + 1) * 4 > tam) {
        UnloadFileData(dados);
        cred_sem_video();
        return;
    }

    /* primeiro quadro: cria a textura que vai ser reaproveitada em todos os outros */
    unsigned int o0 = cred_u32(desl), o1 = cred_u32(desl + 4);
    if (o1 <= o0 || (int)o1 > tam) { UnloadFileData(dados); cred_sem_video(); return; }
    Image img = LoadImageFromMemory(".jpg", dados + o0, (int)(o1 - o0));
    if (img.data == NULL) { UnloadFileData(dados); cred_sem_video(); return; }
    Texture2D tela = LoadTextureFromImage(img);
    int formato = img.format;
    UnloadImage(img);
    if (tela.id == 0) { UnloadFileData(dados); cred_sem_video(); return; }
    SetTextureFilter(tela, TEXTURE_FILTER_BILINEAR);

    /* a música do bar para enquanto o vídeo roda e volta sozinha no fim */
    est_suspender_musica();
    est_musica_oculta = 1;   /* os botões da música saem da frente do vídeo */
    Music som = {0};
    int somOk = 0;
    if (est_audio_ok) {
        som = LoadMusicStream(CRED_ARQ_SOM);
        somOk = (som.frameCount > 0);
        if (somOk) {
            som.looping = false;      /* o vídeo toca uma vez só */
            SetMusicVolume(som, 0.7f);
            PlayMusicStream(som);
        }
    }

    double inicio = GetTime();
    int atual = 0;   /* qual quadro está na textura agora */
    int fim = 0;
    while (!fim) {
        double t;
        if (somOk) {
            UpdateMusicStream(som);
            t = GetMusicTimePlayed(som);
            if (!IsMusicStreamPlaying(som) && GetTime() - inicio > 0.7) t = n / (double)fps; /* o som acabou */
        } else {
            t = GetTime() - inicio;
        }
        int quadro = (int)(t * fps);
        if (quadro >= n) { quadro = n - 1; fim = 1; }
        if (quadro < 0) quadro = 0;

        if (quadro != atual) { /* abre o JPEG daquele instante e joga na textura que já existe */
            unsigned int a = cred_u32(desl + quadro * 4), b = cred_u32(desl + (quadro + 1) * 4);
            if (b > a && (int)b <= tam) {
                Image q = LoadImageFromMemory(".jpg", dados + a, (int)(b - a));
                if (q.data) {
                    if (q.width == tela.width && q.height == tela.height && q.format == formato)
                        UpdateTexture(tela, q.data);
                    UnloadImage(q);
                }
            }
            atual = quadro;
        }

        est_begin();
        DrawRectangle(0, 0, EST_LARGURA, EST_ALTURA, BLACK); /* o vídeo tem o palco só para ele */
        /* encaixa o vídeo na tela inteira sem distorcer (sobram faixas pretas em cima/embaixo) */
        float esc = (float)EST_LARGURA / tela.width;
        if ((float)EST_ALTURA / tela.height < esc) esc = (float)EST_ALTURA / tela.height;
        float dw = tela.width * esc, dh = tela.height * esc;
        DrawTexturePro(tela, (Rectangle){0, 0, (float)tela.width, (float)tela.height},
                       (Rectangle){(EST_LARGURA - dw) / 2, (EST_ALTURA - dh) / 2, dw, dh},
                       (Vector2){0, 0}, 0.0f, WHITE);

        /* barrinha de quanto já passou */
        float prog = (float)quadro / (n - 1 > 0 ? n - 1 : 1);
        float bl = EST_LARGURA * 0.5f, bx = (EST_LARGURA - bl) / 2, by = EST_ALTURA - 34.0f;
        DrawRectangleRounded((Rectangle){bx, by, bl, 6}, 1.0f, 6, (Color){255, 255, 255, 60});
        if (prog > 0) DrawRectangleRounded((Rectangle){bx, by, bl * prog, 6}, 1.0f, 6, EST_AMARELO);

        /* o aviso de como sair some depois de uns segundos para não atrapalhar */
        double vis = 4.5 - t;
        if (vis > 0) {
            unsigned char op = (unsigned char)(255 * (vis > 1 ? 1 : vis));
#ifdef TRUCO_TOQUE
            const char *aviso = "Toque em \"Voltar\" para sair dos créditos";
#else
            const char *aviso = "ESC para voltar ao menu";
#endif
            Color c = EST_CREME;
            c.a = op;
            est_texto_centro(aviso, EST_LARGURA / 2.0f, by - 34, 20, c);
        }
        est_end();

        if (ui_esc_sair()) fim = 1;
    }

    if (somOk) { StopMusicStream(som); UnloadMusicStream(som); }
    UnloadTexture(tela);
    UnloadFileData(dados);
    est_musica_oculta = 0;
    est_retomar_musica();
    ui_esc_pedido = 0; /* o ESC que fechou os créditos não pode vazar para o menu */
}
#endif
