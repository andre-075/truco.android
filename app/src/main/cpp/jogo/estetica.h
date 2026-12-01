/*======================= BIBLIOTECA ESTETICA (raylib) =======================
 * Tudo que é "visual e sonoro" do jogo fica aqui:
 *   - MÚSICAS: tocam em ordem aleatória (pasta "musicas/"), com funções de
 *              mutar (est_mutar_musica) e passar (est_passar_musica);
 *   - FUNDOS : imagem do Bar do Pato na tela inicial e imagens aleatórias
 *              (pasta "fundos/") durante o jogo - só trocam quando uma partida acaba;
 *   - FONTES, BOTÕES, PAINÉIS, CARTAS e NAIPES desenhados na tela.
 *
 * Todas as telas devem desenhar entre est_begin() e est_end(): é lá dentro
 * que a música é atualizada e que os botões de som aparecem.
 *===========================================================================*/
#ifndef estetica_h
#define estetica_h

#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <dirent.h>
#include "tipos.h"
#include "plataforma.h"

/* Tamanho LÓGICO do desenho (o jogo é desenhado neste tamanho e depois esticado para a tela):
 *   deitado (paisagem) = 1280x720   |   em pé (retrato, celular girado) = 720x1280
 * Em pé o layout do jogo muda de lugar (veja EST_RETRATO em ui.h). */
static int est_larg = 1280, est_alt = 720;
#define EST_LARGURA est_larg
#define EST_ALTURA  est_alt
#define EST_RETRATO (est_alt > est_larg)
#define EST_MAX_MUSICAS 64
#define EST_MAX_FUNDOS 32

#define EST_FUNDO_INICIO 0
#define EST_FUNDO_JOGO 1

#define EST_CARTA_BAIXO 1
#define EST_CARTA_DESTAQUE 2
#define EST_CARTA_VAZIA 4

/* ---------- paleta (cores do Bar do Pato) ---------- */
#define EST_PAINEL    ((Color){22, 17, 14, 225})
#define EST_AMARELO   ((Color){242, 194, 48, 255})
#define EST_VERMELHO  ((Color){181, 72, 58, 255})
#define EST_VERDE     ((Color){46, 125, 79, 255})
#define EST_CREME     ((Color){246, 236, 214, 255})
#define EST_CINZA     ((Color){170, 160, 145, 255})
#define EST_AZUL      ((Color){110, 200, 230, 255})

/* ---------- estado interno ---------- */
static Font est_fonte, est_fonte_neg;
static int est_fonte_propria = 0;

static int  est_audio_ok = 0;
static char est_mus_arq[EST_MAX_MUSICAS][300];
static char est_mus_nome[EST_MAX_MUSICAS][300];
static int  est_mus_n = 0;
static int  est_ordem[EST_MAX_MUSICAS];
static int  est_pos = -1;
static int  est_ultima = -1;
static Music est_musica;
static int  est_musica_carregada = 0;
static int  est_mudo = 0;

static char est_fundo_arq[EST_MAX_FUNDOS][300];
static int  est_fundo_n = 0;
static int  est_fundo_atual = -1;
static Texture2D est_tex_jogo;
static int  est_tex_jogo_ok = 0;
static Texture2D est_tex_inicio;
static int  est_tex_inicio_ok = 0;
static int  est_modo_fundo = EST_FUNDO_INICIO;
static int  est_hover = 0;

/* mesa de plástico (inteira e as duas metades usadas na animação de quebra) */
static Texture2D est_tex_mesa, est_tex_mesa_e, est_tex_mesa_d;
static int  est_tex_mesa_ok = 0;
static Texture2D est_tex_skill;    /* imagens/skillcheck.png: o disco do teste de reflexo */
static int  est_tex_skill_ok = 0;
static Texture2D est_tex_mao[2];   /* imagens/mao_a.png e mao_b.png: mãos que batem na mesa */
static int  est_tex_mao_ok[2] = {0, 0};

/* o quanto o fundo do jogo é escurecido (0 = sem escurecer). Fica bem claro depois que a mesa quebra. */
static unsigned char est_jogo_escuro = 85;

/* ESC: quem quiser reagir ao ESC (menu de pausa) coloca uma função aqui. NULL = ESC não faz nada.
 * O ESC nunca fecha o programa (main.c desliga a tecla de saída da raylib). */
static void (*est_esc_hook)(void) = NULL;
static int  est_em_esc = 0;
static int  est_esc_virtual = 0; /* botão "Voltar" do celular / tecla Voltar do Android */
static RenderTexture2D est_alvo;   /* o jogo é desenhado em 1280x720 e esticado para a janela / tela cheia */
static int  est_alvo_ok = 0;

static void est_sair_agora(void);

/* ---------------- TAMANHO REAL DA TELA / TOQUE ----------------
 * No Android a superfície muda de tamanho quando o celular gira, mas a raylib não avisa:
 * perguntamos direto para a janela nativa. O toque chega em coordenadas dessa superfície
 * (SetMouseOffset/SetMouseScale não valem para toque), então convertemos à mão. */
static float est_m_ox = 0, est_m_oy = 0, est_m_esc = 1;

static int est_tela_w(void) {
#ifdef TRUCO_ANDROID
    ANativeWindow *w = GetAndroidApp() ? GetAndroidApp()->window : NULL;
    if (w) { int v = ANativeWindow_getWidth(w); if (v > 0) return v; }
#endif
    return GetScreenWidth();
}
static int est_tela_h(void) {
#ifdef TRUCO_ANDROID
    ANativeWindow *w = GetAndroidApp() ? GetAndroidApp()->window : NULL;
    if (w) { int v = ANativeWindow_getHeight(w); if (v > 0) return v; }
#endif
    return GetScreenHeight();
}

#ifdef TRUCO_ANDROID
static Vector2 est_mouse(void) { /* toque -> coordenadas do jogo */
    Vector2 p = GetTouchPosition(0);
    return (Vector2){(p.x - est_m_ox) / est_m_esc, (p.y - est_m_oy) / est_m_esc};
}
#define GetMousePosition est_mouse
#endif

#ifdef TRUCO_WEB
/* No navegador o toque vira "mouse" só na posição; o clique em si não é confiável (o botão sobe e
 * desce no mesmo quadro). Então o dedo na tela é tratado como o botão esquerdo do mouse. */
static int est_t_press = 0, est_t_solta = 0, est_t_baixo = 0;
/* o shell (web/shell.html) anota cada toque/soltura; aqui lemos e zeramos a anotação */
EM_JS(int, est_js_toma, (int qual), { var k = qual ? 'ls' : 'ld'; var v = Module[k] | 0; Module[k] = 0; return v; });
static void est_dedo_atualiza(void) {
    est_t_press = est_js_toma(0);
    est_t_solta = est_js_toma(1);
    est_t_baixo = est_t_press || GetTouchPointCount() > 0;
}
static int est_web_press(int b) { return IsMouseButtonPressed(b) || (b == MOUSE_BUTTON_LEFT && est_t_press); }
static int est_web_solto(int b) { return IsMouseButtonReleased(b) || (b == MOUSE_BUTTON_LEFT && est_t_solta); }
static int est_web_baixo(int b) { return IsMouseButtonDown(b) || (b == MOUSE_BUTTON_LEFT && est_t_baixo); }
#define IsMouseButtonPressed est_web_press
#define IsMouseButtonReleased est_web_solto
#define IsMouseButtonDown est_web_baixo
#endif

/* ===================================================================== */
/*                               FONTES                                  */
/* ===================================================================== */
static int est_termina_com_f(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    if (a < b) return 0;
    for (size_t i = 0; i < b; i++) {
        char c = s[a - b + i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != suf[i]) return 0;
    }
    return 1;
}

#define est_termina_com est_termina_com_f

/* o arquivo existe? (no Android os arquivos ficam dentro do APK, então testamos abrindo pela raylib) */
static int est_existe(const char *arq) {
    int n = 0;
    unsigned char *d = LoadFileData(arq, &n);
    if (d) UnloadFileData(d);
    return d != NULL && n > 0;
}

/* Lista os arquivos de uma pasta com certas extensões. Dentro do APK não dá para listar pastas, então
 * lê "pasta/lista.txt" (um nome por linha) quando opendir falha. */
static int est_lista_pasta(const char *pasta, const char *const *ext, int next, char nomes[][300], int max) {
    int n = 0;
    DIR *d = opendir(pasta);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL && n < max) {
            int ok = 0;
            for (int i = 0; i < next; i++) if (est_termina_com_f(e->d_name, ext[i])) ok = 1;
            if (!ok) continue;
            snprintf(nomes[n++], 300, "%s", e->d_name);
        }
        closedir(d);
    }
    if (n == 0) {
        char arq[400];
        snprintf(arq, sizeof arq, "%s/lista.txt", pasta);
        char *txt = LoadFileText(arq);
        if (txt) {
            for (char *l = strtok(txt, "\r\n"); l && n < max; l = strtok(NULL, "\r\n")) {
                int ok = 0;
                for (int i = 0; i < next; i++) if (est_termina_com_f(l, ext[i])) ok = 1;
                if (ok) snprintf(nomes[n++], 300, "%s", l);
            }
            UnloadFileText(txt);
        }
    }
    return n;
}

static void est_carregar_fontes(void) {
    est_fonte = GetFontDefault();
    est_fonte_neg = GetFontDefault();
    est_fonte_propria = 0;
    if (est_existe("fonts/DejaVuSans.ttf") && est_existe("fonts/DejaVuSans-Bold.ttf")) {
        int cps[224];
        for (int i = 0; i < 224; i++) cps[i] = 32 + i; /* ASCII + Latin-1 (acentos) */
        est_fonte = LoadFontEx("fonts/DejaVuSans.ttf", 48, cps, 224);
        est_fonte_neg = LoadFontEx("fonts/DejaVuSans-Bold.ttf", 48, cps, 224);
        SetTextureFilter(est_fonte.texture, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(est_fonte_neg.texture, TEXTURE_FILTER_BILINEAR);
        est_fonte_propria = 1;
    }
}

static float est_largura_f(Font f, const char *t, float tam) {
    return MeasureTextEx(f, t, tam, tam / 40.0f).x;
}
static float est_largura(const char *t, float tam)     { return est_largura_f(est_fonte, t, tam); }
static float est_largura_neg(const char *t, float tam) { return est_largura_f(est_fonte_neg, t, tam); }

static void est_texto(const char *t, float x, float y, float tam, Color c) {
    DrawTextEx(est_fonte, t, (Vector2){x, y}, tam, tam / 40.0f, c);
}
static void est_texto_neg(const char *t, float x, float y, float tam, Color c) {
    DrawTextEx(est_fonte_neg, t, (Vector2){x, y}, tam, tam / 40.0f, c);
}
static void est_texto_centro(const char *t, float cx, float y, float tam, Color c) {
    est_texto(t, cx - est_largura(t, tam) / 2, y, tam, c);
}
static void est_texto_neg_centro(const char *t, float cx, float y, float tam, Color c) {
    est_texto_neg(t, cx - est_largura_neg(t, tam) / 2, y, tam, c);
}
static void est_texto_direita(const char *t, float xd, float y, float tam, Color c) {
    est_texto(t, xd - est_largura(t, tam), y, tam, c);
}

/* Texto com quebra automática de linha. Retorna a altura ocupada.
 * desenhar = 0 só mede (útil para calcular o tamanho de um painel). */
static float est_quebra(const char *txt, float x, float y, float w, float tam, Color cor, int desenhar) {
    float lh = tam * 1.35f, yy = y;
    char linha[1300], palavra[200], teste[1600];
    linha[0] = 0;
    const char *p = txt;
    while (*p) {
        int k = 0;
        while (*p && *p != ' ' && *p != '\n' && k < 199) palavra[k++] = *p++;
        palavra[k] = 0;
        if (linha[0]) snprintf(teste, sizeof teste, "%s %s", linha, palavra);
        else          snprintf(teste, sizeof teste, "%s", palavra);
        if (linha[0] && est_largura(teste, tam) > w) {
            if (desenhar) est_texto(linha, x, yy, tam, cor);
            yy += lh;
            snprintf(linha, sizeof linha, "%s", palavra);
        } else {
            snprintf(linha, sizeof linha, "%s", teste);
        }
        if (*p == '\n') {
            if (desenhar) est_texto(linha, x, yy, tam, cor);
            yy += lh;
            linha[0] = 0;
            p++;
        } else if (*p == ' ') {
            p++;
        }
    }
    if (linha[0]) {
        if (desenhar) est_texto(linha, x, yy, tam, cor);
        yy += lh;
    }
    return yy - y;
}

static Color est_cor_dupla(int dupla) { return (dupla == 1) ? EST_AMARELO : EST_AZUL; }

/* Deixa a primeira letra maiúscula (só para exibir; o nome salvo continua minúsculo) */
static void est_capitaliza(const char *src, char *dst, size_t n) {
    snprintf(dst, n, "%s", src);
    if (dst[0] >= 'a' && dst[0] <= 'z') dst[0] = (char)(dst[0] - 'a' + 'A');
}

/* ===================================================================== */
/*                              MÚSICAS                                  */
/* ===================================================================== */

static void est_listar_musicas(void) {
    static char nomes[EST_MAX_MUSICAS][300];
    static const char *const ext[] = {".mp3", ".ogg", ".wav"};
    int n = est_lista_pasta("musicas", ext, 3, nomes, EST_MAX_MUSICAS);
    est_mus_n = 0;
    for (int i = 0; i < n; i++) {
        snprintf(est_mus_arq[est_mus_n], sizeof est_mus_arq[0], "musicas/%s", nomes[i]);
        /* nome exibido: sem extensão e sem o prefixo "NN - " */
        char nome[300];
        snprintf(nome, sizeof nome, "%s", nomes[i]);
        char *ponto = strrchr(nome, '.');
        if (ponto) *ponto = 0;
        char *ini = nome;
        if (nome[0] >= '0' && nome[0] <= '9' && nome[1] >= '0' && nome[1] <= '9' && nome[2] == ' ' && nome[3] == '-' && nome[4] == ' ')
            ini = nome + 5;
        snprintf(est_mus_nome[est_mus_n], sizeof est_mus_nome[0], "%s", ini);
        est_mus_n++;
    }
}

static void est_embaralhar_musicas(void) {
    for (int i = 0; i < est_mus_n; i++) est_ordem[i] = i;
    for (int i = est_mus_n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = est_ordem[i]; est_ordem[i] = est_ordem[j]; est_ordem[j] = t;
    }
    /* evita repetir logo de cara a música que acabou de tocar */
    if (est_mus_n > 1 && est_ordem[0] == est_ultima) {
        int t = est_ordem[0]; est_ordem[0] = est_ordem[1]; est_ordem[1] = t;
    }
}

static void est_tocar_posicao(void) {
    if (est_musica_carregada) {
        StopMusicStream(est_musica);
        UnloadMusicStream(est_musica);
        est_musica_carregada = 0;
    }
    int idx = est_ordem[est_pos];
    est_musica = LoadMusicStream(est_mus_arq[idx]);
    if (est_musica.frameCount > 0) {
        est_musica.looping = false;
        SetMusicVolume(est_musica, 0.7f);
        PlayMusicStream(est_musica);
        est_musica_carregada = 1;
        est_ultima = idx;
    }
}

/* PASSAR MÚSICA: vai para a próxima da lista aleatória (embaralha de novo quando a lista acaba) */
static void est_passar_musica(void) {
    if (!est_audio_ok || est_mus_n == 0) return;
    for (int tentativa = 0; tentativa < est_mus_n; tentativa++) {
        est_pos++;
        if (est_pos >= est_mus_n) {
            est_embaralhar_musicas();
            est_pos = 0;
        }
        est_tocar_posicao();
        if (est_musica_carregada) return; /* se o arquivo falhar, tenta a seguinte */
    }
}

/* MUTAR MÚSICA: liga/desliga o som (a música continua "rodando" em silêncio) */
#define EST_VOLUME_MAX 1.0f     /* a barra vai de 0 a 100% */
/* VOLUME geral: a barra mostra 0% a 100% e o GANHO real do som vai de 0x (barra em 0%) até 6x = 600% (barra em 100%):
 * ganho = 6 * barra. Em 50% o ganho é 300%. Acima de ~1/3 da barra o som já começa a estourar (distorcer).
 * (Com o piso em 300% o som ficava estourado em qualquer ponto e a barra parecia não fazer nada.) */
static float est_volume = 0.5f;
#define EST_GANHO(b) (6.0f * (b))

static void est_aplicar_volume(void) {
    if (est_audio_ok) SetMasterVolume(est_mudo ? 0.0f : EST_GANHO(est_volume));
}

static void est_mutar_musica(void) {
    est_mudo = !est_mudo;
    est_aplicar_volume();
}

/* Muda o volume (0..1). Mexer no volume tira o mudo se estiver ligado. */
static void est_definir_volume(float v) {
    if (v < 0) v = 0;
    if (v > EST_VOLUME_MAX) v = EST_VOLUME_MAX;
    est_volume = v;
    est_mudo = 0;
    est_aplicar_volume();
}

static double est_voz_fim = 0;   /* até quando algum personagem está falando (a música abaixa) */
static float  est_duck = 1.0f;

/* A música de fundo fica parada enquanto roda o vídeo dos créditos (senão tocaria por cima dele). */
static int est_musica_suspensa = 0;

static void est_suspender_musica(void) {
    if (est_musica_suspensa) return;
    est_musica_suspensa = 1;
    if (est_audio_ok && est_musica_carregada) PauseMusicStream(est_musica);
}

static void est_retomar_musica(void) {
    if (!est_musica_suspensa) return;
    est_musica_suspensa = 0;
    if (est_audio_ok && est_musica_carregada) ResumeMusicStream(est_musica);
}

static void est_atualizar_musica(void) {
    if (est_musica_suspensa) return;
    if (!est_audio_ok || !est_musica_carregada) return;
    UpdateMusicStream(est_musica);
    est_duck += (((GetTime() < est_voz_fim) ? 0.25f : 1.0f) - est_duck) * 0.12f; /* abaixa suave e volta suave */
    SetMusicVolume(est_musica, 0.7f * est_duck);
    if (!IsMusicStreamPlaying(est_musica)) est_passar_musica(); /* acabou: toca a próxima */
}

/* ===================================================================== */
/*                               FUNDOS                                  */
/* ===================================================================== */
static void est_listar_fundos(void) {
    static char nomes[EST_MAX_FUNDOS][300];
    static const char *const ext[] = {".png", ".jpg", ".jpeg"};
    int n = est_lista_pasta("fundos", ext, 3, nomes, EST_MAX_FUNDOS);
    est_fundo_n = 0;
    for (int i = 0; i < n; i++) {
        snprintf(est_fundo_arq[est_fundo_n], sizeof est_fundo_arq[0], "fundos/%s", nomes[i]);
        est_fundo_n++;
    }
}

/* Sorteia um novo fundo para o jogo (nunca repete o anterior, se houver mais de um).
 * Deve ser chamada só quando uma partida termina. */
static void est_sortear_fundo_jogo(void) {
    if (est_fundo_n == 0) return;
    int novo = rand() % est_fundo_n;
    if (est_fundo_n > 1)
        while (novo == est_fundo_atual) novo = rand() % est_fundo_n;
    if (est_tex_jogo_ok) { UnloadTexture(est_tex_jogo); est_tex_jogo_ok = 0; }
    est_tex_jogo = LoadTexture(est_fundo_arq[novo]);
    est_tex_jogo_ok = (est_tex_jogo.width > 0);
    est_fundo_atual = novo;
}

static void est_usar_fundo(int modo) { est_modo_fundo = modo; }

/* Desenha a textura preenchendo a tela inteira (corta o que sobrar).
 * focoY: 0 = alinha ao topo, 1 = alinha à base. */
static void est_desenha_cover(Texture2D t, float focoY, unsigned char escuro) {
    float sx = (float)EST_LARGURA / t.width, sy = (float)EST_ALTURA / t.height;
    float s = sx > sy ? sx : sy;
    float w = t.width * s, h = t.height * s;
    float x = (EST_LARGURA - w) / 2, y = (EST_ALTURA - h) * focoY;
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height}, (Rectangle){x, y, w, h}, (Vector2){0, 0}, 0, WHITE);
    DrawRectangle(0, 0, EST_LARGURA, EST_ALTURA, (Color){0, 0, 0, escuro});
}

static void est_desenha_fundo(void) {
    if (est_modo_fundo == EST_FUNDO_INICIO && est_tex_inicio_ok) {
        /* a foto do bar é "em pé": sobe e desce devagar mostrando a placa e a galera */
        float foco = 0.62f + 0.28f * sinf((float)GetTime() * 0.12f);
        est_desenha_cover(est_tex_inicio, foco, 40);
    } else if (est_modo_fundo == EST_FUNDO_JOGO && est_tex_jogo_ok) {
        est_desenha_cover(est_tex_jogo, 0.5f, est_jogo_escuro);
    } else {
        DrawRectangle(0, 0, EST_LARGURA, EST_ALTURA, (Color){30, 50, 38, 255});
    }
}

/* ===================================================================== */
/*                       PAINÉIS, BOTÕES, QUADRO                         */
/* ===================================================================== */
static void est_painel_cor(Rectangle r, Color fundo, Color borda) {
    DrawRectangleRounded((Rectangle){r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 0.06f, 8, borda);
    DrawRectangleRounded(r, 0.06f, 8, fundo);
}
static void est_painel(Rectangle r) { est_painel_cor(r, EST_PAINEL, EST_AMARELO); }

/* Botão: desenha e devolve 1 no frame em que foi clicado */
static int est_botao_ex(Rectangle r, const char *txt, float tam, Color base, int habilitado) {
    Vector2 m = GetMousePosition();
    int sobre = habilitado && CheckCollisionPointRec(m, r);
    int baixo = sobre && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    Color c = base;
    if (!habilitado) { c.r = (unsigned char)(c.r / 2); c.g = (unsigned char)(c.g / 2); c.b = (unsigned char)(c.b / 2); }
    else if (baixo) { c.r = (unsigned char)(c.r * 0.7f); c.g = (unsigned char)(c.g * 0.7f); c.b = (unsigned char)(c.b * 0.7f); }
    else if (sobre) { c.r = (unsigned char)(c.r + (255 - c.r) * 0.25f); c.g = (unsigned char)(c.g + (255 - c.g) * 0.25f); c.b = (unsigned char)(c.b + (255 - c.b) * 0.25f); }
    DrawRectangleRounded((Rectangle){r.x, r.y + 3, r.width, r.height}, 0.25f, 8, (Color){0, 0, 0, 110});
    DrawRectangleRounded((Rectangle){r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 0.25f, 8, sobre ? EST_AMARELO : (Color){20, 14, 10, 255});
    DrawRectangleRounded(r, 0.25f, 8, c);
    float w = est_largura_neg(txt, tam);
    est_texto_neg(txt, r.x + (r.width - w) / 2, r.y + (r.height - tam * 1.2f) / 2 + 1, tam, habilitado ? EST_CREME : EST_CINZA);
    if (sobre) est_hover = 1;
    return sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
static int est_botao(Rectangle r, const char *txt, float tam, Color base) { return est_botao_ex(r, txt, tam, base, 1); }

/* Barra de volume: clique ou arraste. Também aceita a roda do mouse por cima. */
static int est_slider_arrastando = 0;
static void est_barra_volume(Rectangle r) {
    Vector2 m = GetMousePosition();
    Rectangle area = {r.x - 6, r.y - 8, r.width + 12, r.height + 16};
    int sobre = CheckCollisionPointRec(m, area);
    if (sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) est_slider_arrastando = 1;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) est_slider_arrastando = 0;
    if (est_slider_arrastando) est_definir_volume((m.x - r.x) / r.width * EST_VOLUME_MAX);
    if (sobre) {
        float w = GetMouseWheelMove();
        if (w != 0) est_definir_volume(est_volume + w * 0.05f);
        est_hover = 1;
    }
    float v = (est_mudo ? 0.0f : est_volume) / EST_VOLUME_MAX; /* 0..1 da barra */
    DrawRectangleRounded(r, 1.0f, 6, (Color){0, 0, 0, 150});
    if (v > 0) DrawRectangleRounded((Rectangle){r.x, r.y, r.width * v, r.height}, 1.0f, 6, est_volume > 0.66f ? (Color){235, 70, 50, 255} : EST_AMARELO);
    DrawCircle((int)(r.x + r.width * v), (int)(r.y + r.height / 2), r.height * 0.9f, EST_CREME);
}

/* Nos créditos os controles somem para não atrapalhar o vídeo; voltam se o mouse subir até eles. */
static int est_musica_oculta = 0;

/* Controles de música (aparecem em TODAS as telas, no canto superior direito) */
static void est_controles_musica(void) {
    float x = EST_LARGURA - 306.0f;
#ifndef TRUCO_TOQUE
    if (est_musica_oculta) {
        Vector2 mm = GetMousePosition();
        if (mm.y > 110 || mm.x < x - 20) return;
    }
#endif
    if (est_botao((Rectangle){x, 12, 84, 34}, est_mudo ? "Ativar" : "Mutar", 16, est_mudo ? EST_VERMELHO : (Color){60, 50, 45, 255}))
        est_mutar_musica();
    if (est_botao_ex((Rectangle){x + 90, 12, 104, 34}, "Próxima >>", 16, (Color){60, 50, 45, 255}, est_mus_n > 0 && !est_musica_suspensa))
        est_passar_musica();
#ifdef TRUCO_TOQUE
    /* celular: não há tecla ESC; este botão faz o mesmo que ESC (pausa / voltar) */
    if (est_botao((Rectangle){x + 200, 12, 100, 34}, "Voltar", 16, (Color){60, 50, 45, 255}))
        est_esc_virtual = 1;
#else
    if (est_botao((Rectangle){x + 200, 12, 100, 34}, IsWindowFullscreen() ? "Janela" : "Tela cheia", 16, (Color){60, 50, 45, 255}))
        ToggleFullscreen();
#endif
    char linha[340];
    if (est_musica_suspensa)       snprintf(linha, sizeof linha, "Créditos");
    else if (est_mus_n == 0)       snprintf(linha, sizeof linha, "Sem musicas (pasta musicas/)");
    else if (est_musica_carregada) snprintf(linha, sizeof linha, "Tocando: %s", est_mus_nome[est_ultima]);
    else                           snprintf(linha, sizeof linha, "Sem som");
    BeginScissorMode((int)x - 4, 50, 290, 24);
    DrawRectangle((int)x - 4, 50, 290, 22, (Color){0, 0, 0, 120});
    float tw = est_largura(linha, 14);
    if (tw <= 268) {
        est_texto(linha, x, 52, 14, EST_CREME);
    } else { /* nome grande: rola o texto para o lado para dar para ler inteiro */
        float desl = fmodf((float)GetTime() * 35.0f, tw + 50.0f);
        est_texto(linha, x - desl, 52, 14, EST_CREME);
        est_texto(linha, x - desl + tw + 50.0f, 52, 14, EST_CREME);
    }
    EndScissorMode();
    /* volume */
    char vol[24];
    snprintf(vol, sizeof vol, "Vol %d%%", (int)((est_mudo ? 0.0f : est_volume) * 100 + 0.5f));
    DrawRectangle((int)x - 4, 76, 290, 22, (Color){0, 0, 0, 120});
    est_texto(vol, x, 79, 14, EST_CREME);
    est_barra_volume((Rectangle){x + 78, 83, 190, 8});
}

/* A tela girou? troca entre o formato deitado e o em pé (e refaz a textura onde o jogo é desenhado). */
static void est_ajusta_canvas(void) {
    int sw = est_tela_w(), sh = est_tela_h();
    if (sw <= 0 || sh <= 0) return;
#ifdef TRUCO_ANDROID
    { /* a tela girou? faz o buffer de vídeo acompanhar o novo tamanho da janela */
        static int ultW = 0, ultH = 0;
        if (sw != ultW || sh != ultH) {
            ultW = sw; ultH = sh;
            ANativeWindow *w = GetAndroidApp() ? GetAndroidApp()->window : NULL;
            if (w) ANativeWindow_setBuffersGeometry(w, 0, 0, 0);
        }
    }
#endif
    int l = (sh > sw) ? 720 : 1280, a = (sh > sw) ? 1280 : 720;
    if (l == est_larg && a == est_alt) return;
    est_larg = l;
    est_alt = a;
    if (est_alvo_ok) {
        UnloadRenderTexture(est_alvo);
        est_alvo = LoadRenderTexture(est_larg, est_alt);
        est_alvo_ok = (est_alvo.texture.width > 0);
        if (est_alvo_ok) SetTextureFilter(est_alvo.texture, TEXTURE_FILTER_BILINEAR);
    }
}

/* Todo frame de qualquer tela começa e termina com estas duas funções */
static void est_begin(void) {
#ifdef TRUCO_WEB
    est_dedo_atualiza();
#endif
    est_ajusta_canvas();
    int pediuEsc = IsKeyPressed(KEY_ESCAPE) || est_esc_virtual;
#ifdef TRUCO_ANDROID
    if (IsKeyPressed(KEY_BACK)) pediuEsc = 1; /* tecla Voltar do Android */
#endif
    est_esc_virtual = 0;
    if (est_esc_hook && !est_em_esc && pediuEsc) { /* ESC: abre o menu de pausa */
        est_em_esc = 1;
        est_esc_hook();
        est_em_esc = 0;
    }
#ifndef TRUCO_TOQUE
    if (IsKeyPressed(KEY_F11)) ToggleFullscreen(); /* F11: tela cheia / janela */
#endif
    est_atualizar_musica();
    if (est_alvo_ok) BeginTextureMode(est_alvo); else BeginDrawing();
    ClearBackground(BLACK);
    est_desenha_fundo();
    est_hover = 0;
}
static void est_end(void) {
    est_controles_musica();
    SetMouseCursor(est_hover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    if (est_alvo_ok) { /* estica os 1280x720 para a janela inteira, mantendo a proporção (faixas pretas se preciso) */
        EndTextureMode();
        float sw = (float)est_tela_w(), sh = (float)est_tela_h();
        float esc = sw / EST_LARGURA < sh / EST_ALTURA ? sw / EST_LARGURA : sh / EST_ALTURA;
        float dw = EST_LARGURA * esc, dh = EST_ALTURA * esc, ox = (sw - dw) / 2, oy = (sh - dh) / 2;
        BeginDrawing();
#ifdef TRUCO_ANDROID
        /* a raylib deixa a área de desenho no tamanho de quando o app abriu; refazemos a cada frame
         * para o jogo acompanhar o giro da tela (EndTextureMode acabou de restaurar a antiga) */
        rlDrawRenderBatchActive();
        rlViewport(0, 0, (int)sw, (int)sh);
        rlMatrixMode(RL_PROJECTION);
        rlLoadIdentity();
        rlOrtho(0, sw, sh, 0, 0.0, 1.0);
        rlMatrixMode(RL_MODELVIEW);
        rlLoadIdentity();
#endif
        ClearBackground(BLACK);
        DrawTexturePro(est_alvo.texture, (Rectangle){0, 0, (float)EST_LARGURA, -(float)EST_ALTURA}, (Rectangle){ox, oy, dw, dh}, (Vector2){0, 0}, 0.0f, WHITE);
        SetMouseOffset((int)-ox, (int)-oy); /* o mouse continua valendo nas coordenadas do jogo */
        SetMouseScale(1.0f / esc, 1.0f / esc);
        est_m_ox = ox; est_m_oy = oy; est_m_esc = esc; /* idem para o toque (Android) */
    }
    EndDrawing();
    if (WindowShouldClose()) est_sair_agora(); /* só o X da janela; o ESC está desativado */
}

/* ===================================================================== */
/*                           CARTAS E NAIPES                             */
/* ===================================================================== */
/* DrawTriangle só aparece com os vértices em uma ordem específica; aqui isso é corrigido */
static void est_tri(Vector2 a, Vector2 b, Vector2 c, Color cor) {
    float cr = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cr < 0) DrawTriangle(a, b, c, cor);
    else        DrawTriangle(a, c, b, cor);
}

/* Desenha um naipe cabendo em um quadrado de lado ~2r centrado em (cx, cy) */
static void est_naipe(char naipe, float cx, float cy, float r, Color c) {
    switch (naipe) {
        case 'O': /* Ouros: losango */
            est_tri((Vector2){cx, cy - r * 1.1f}, (Vector2){cx - r * 0.8f, cy}, (Vector2){cx + r * 0.8f, cy}, c);
            est_tri((Vector2){cx, cy + r * 1.1f}, (Vector2){cx - r * 0.8f, cy}, (Vector2){cx + r * 0.8f, cy}, c);
            break;
        case 'C': /* Copas: coração */
            DrawCircleV((Vector2){cx - r * 0.5f, cy - r * 0.35f}, r * 0.56f, c);
            DrawCircleV((Vector2){cx + r * 0.5f, cy - r * 0.35f}, r * 0.56f, c);
            est_tri((Vector2){cx - r * 1.04f, cy - r * 0.12f}, (Vector2){cx + r * 1.04f, cy - r * 0.12f}, (Vector2){cx, cy + r * 1.0f}, c);
            break;
        case 'E': /* Espadas: coração de cabeça para baixo + cabo */
            DrawCircleV((Vector2){cx - r * 0.5f, cy + r * 0.1f}, r * 0.56f, c);
            DrawCircleV((Vector2){cx + r * 0.5f, cy + r * 0.1f}, r * 0.56f, c);
            est_tri((Vector2){cx - r * 1.04f, cy - r * 0.02f}, (Vector2){cx + r * 1.04f, cy - r * 0.02f}, (Vector2){cx, cy - r * 1.05f}, c);
            est_tri((Vector2){cx, cy + r * 0.1f}, (Vector2){cx - r * 0.4f, cy + r * 1.0f}, (Vector2){cx + r * 0.4f, cy + r * 1.0f}, c);
            break;
        case 'P': /* Paus: trevo */
            DrawCircleV((Vector2){cx, cy - r * 0.5f}, r * 0.5f, c);
            DrawCircleV((Vector2){cx - r * 0.56f, cy + r * 0.28f}, r * 0.5f, c);
            DrawCircleV((Vector2){cx + r * 0.56f, cy + r * 0.28f}, r * 0.5f, c);
            est_tri((Vector2){cx, cy + r * 0.1f}, (Vector2){cx - r * 0.35f, cy + r * 1.0f}, (Vector2){cx + r * 0.35f, cy + r * 1.0f}, c);
            break;
        default:
            break;
    }
}

/* 11 = Q (Dama), 12 = J (Valete), 13 = K (Rei), 14 = A (Ás) */
static const char *est_rotulo_carta(int numero, char buf[4]) {
    switch (numero) {
        case 11: snprintf(buf, 4, "Q"); break;
        case 12: snprintf(buf, 4, "J"); break;
        case 13: snprintf(buf, 4, "K"); break;
        case 14: snprintf(buf, 4, "A"); break;
        default: snprintf(buf, 4, "%d", numero); break;
    }
    return buf;
}

static const char *est_nome_naipe(char naipe) {
    switch (naipe) {
        case 'O': return "Ouros";
        case 'E': return "Espadas";
        case 'C': return "Copas";
        case 'P': return "Paus";
    }
    return "";
}

static void est_carta(Rectangle r, carta c, int flags) {
    const float rad = 0.09f;
    if (flags & EST_CARTA_VAZIA) {
        DrawRectangleRounded(r, rad, 8, (Color){0, 0, 0, 70});
        DrawRectangleLinesEx(r, 2, (Color){255, 255, 255, 60});
        return;
    }
    DrawRectangleRounded((Rectangle){r.x + 4, r.y + 6, r.width, r.height}, rad, 8, (Color){0, 0, 0, 90});
    float b = (flags & EST_CARTA_DESTAQUE) ? 4.0f : 2.0f;
    Color borda = (flags & EST_CARTA_DESTAQUE) ? EST_AMARELO : (Color){40, 30, 25, 255};
    DrawRectangleRounded((Rectangle){r.x - b, r.y - b, r.width + 2 * b, r.height + 2 * b}, rad, 8, borda);

    if (flags & EST_CARTA_BAIXO) {
        DrawRectangleRounded(r, rad, 8, (Color){150, 40, 40, 255});
        DrawRectangleRounded((Rectangle){r.x + 8, r.y + 8, r.width - 16, r.height - 16}, rad, 8, (Color){105, 24, 30, 255});
        DrawCircle((int)(r.x + r.width / 2), (int)(r.y + r.height / 2), r.width * 0.24f, EST_AMARELO);
        DrawCircle((int)(r.x + r.width / 2), (int)(r.y + r.height / 2), r.width * 0.18f, (Color){105, 24, 30, 255});
        return;
    }

    DrawRectangleRounded(r, rad, 8, (Color){250, 245, 232, 255});
    Color cor = (c.naipe == 'O' || c.naipe == 'C') ? (Color){190, 30, 40, 255} : (Color){25, 25, 30, 255};
    char rot[4];
    est_rotulo_carta(c.numero, rot);
    float t = r.height * 0.17f;
    est_texto_neg(rot, r.x + r.width * 0.09f, r.y + r.height * 0.03f, t, cor);
    est_naipe(c.naipe, r.x + r.width * 0.09f + est_largura_neg(rot, t) / 2, r.y + r.height * 0.03f + t * 1.65f, r.height * 0.055f, cor);
    est_naipe(c.naipe, r.x + r.width / 2, r.y + r.height * 0.57f, r.height * 0.2f, cor);
    float w = est_largura_neg(rot, t);
    est_texto_neg(rot, r.x + r.width - w - r.width * 0.09f, r.y + r.height - t * 1.3f, t, cor);
}

/* ===================================================================== */
/*                         INÍCIO E FIM DO VISUAL                        */
/* ===================================================================== */
static void est_iniciar(void) {
    est_carregar_fontes();
    est_alvo = LoadRenderTexture(EST_LARGURA, EST_ALTURA);
    est_alvo_ok = est_alvo.id != 0;
    if (est_alvo_ok) SetTextureFilter(est_alvo.texture, TEXTURE_FILTER_BILINEAR);

    InitAudioDevice();
    est_audio_ok = IsAudioDeviceReady();
    est_aplicar_volume(); /* volume inicial: barra em 50% = ganho de 300% */
    if (est_audio_ok) {
        est_listar_musicas();
        if (est_mus_n > 0) {
            est_embaralhar_musicas();
            est_pos = -1;
            est_passar_musica(); /* começa a tocar uma música aleatória */
        }
    }

    est_listar_fundos();
    est_tex_skill = LoadTexture("imagens/skillcheck.png");
    est_tex_skill_ok = est_tex_skill.width > 0;
    if (est_tex_skill_ok) SetTextureFilter(est_tex_skill, TEXTURE_FILTER_BILINEAR);
    est_tex_mao[0] = LoadTexture("imagens/mao_a.png");
    est_tex_mao[1] = LoadTexture("imagens/mao_b.png");
    for (int i = 0; i < 2; i++) {
        est_tex_mao_ok[i] = est_tex_mao[i].width > 0;
        if (est_tex_mao_ok[i]) SetTextureFilter(est_tex_mao[i], TEXTURE_FILTER_BILINEAR);
    }
    est_tex_mesa = LoadTexture("imagens/mesa.png");
    est_tex_mesa_e = LoadTexture("imagens/mesa_esq.png");
    est_tex_mesa_d = LoadTexture("imagens/mesa_dir.png");
    est_tex_mesa_ok = (est_tex_mesa.width > 0 && est_tex_mesa_e.width > 0 && est_tex_mesa_d.width > 0);
    if (est_tex_mesa_ok) {
        SetTextureFilter(est_tex_mesa, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(est_tex_mesa_e, TEXTURE_FILTER_BILINEAR);
        SetTextureFilter(est_tex_mesa_d, TEXTURE_FILTER_BILINEAR);
    }
    est_tex_inicio = LoadTexture("imagens/bar_do_pato.png");
    est_tex_inicio_ok = (est_tex_inicio.width > 0);
    est_sortear_fundo_jogo();
}

static void est_finalizar(void) {
    for (int i = 0; i < 2; i++) if (est_tex_mao_ok[i]) { UnloadTexture(est_tex_mao[i]); est_tex_mao_ok[i] = 0; }
    if (est_tex_skill_ok) { UnloadTexture(est_tex_skill); est_tex_skill_ok = 0; }
    if (est_alvo_ok) { UnloadRenderTexture(est_alvo); est_alvo_ok = 0; }
    if (est_musica_carregada) { StopMusicStream(est_musica); UnloadMusicStream(est_musica); est_musica_carregada = 0; }
    if (est_tex_jogo_ok) { UnloadTexture(est_tex_jogo); est_tex_jogo_ok = 0; }
    if (est_tex_inicio_ok) { UnloadTexture(est_tex_inicio); est_tex_inicio_ok = 0; }
    if (est_tex_mesa_ok) { UnloadTexture(est_tex_mesa); UnloadTexture(est_tex_mesa_e); UnloadTexture(est_tex_mesa_d); est_tex_mesa_ok = 0; }
    if (est_fonte_propria) { UnloadFont(est_fonte); UnloadFont(est_fonte_neg); est_fonte_propria = 0; }
    if (est_audio_ok) { CloseAudioDevice(); est_audio_ok = 0; }
}

static void est_sair_agora(void) {
    est_finalizar();
    CloseWindow();
    exit(0);
}

#endif
