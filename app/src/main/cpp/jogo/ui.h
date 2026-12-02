/*======================= BIBLIOTECA DE INTERFACE (raylib) =======================
 * Substitui os printf/scanf do jogo original. Cada função "ui_..." desenha a mesa
 * e FICA ESPERANDO o jogador responder (clique, tecla), exatamente como o scanf
 * esperava - por isso a lógica do truco quase não precisou mudar.
 *================================================================================*/
#ifndef ui_h
#define ui_h

#include <stdarg.h>
#include <setjmp.h>
#include <math.h>
#include <ctype.h>
#include "estetica.h"
#include "personagens.h"
#include "tipos.h"
#include "fila.h"
#include "listade.h"
#include "arvoreavl.h"
#include "mural.h"
#include "rede.h"

/* A mão mais cara da partida: qual foi (1ª, 2ª...), quanto valeu e que dupla a ganhou */
typedef struct {
    int numero; /* 0 = nenhuma mão registrada */
    int valor;
    int dupla;
} tp_mao_cara;

/* Tudo o que a mesa precisa saber para se desenhar */
typedef struct {
    int ativo;              /* 1 = existe uma partida acontecendo (desenha a mesa) */
    int *placar;            /* int[2] */
    carta *vira, *manilha;
    carta_jogada *mesa;     /* 4 posições, na ordem em que foram jogadas */
    tp_fila *fila;          /* fila de jogadores: o primeiro é o da vez */
    int mao, rodada;
    int *valorMao;
    int esconderMao;        /* 1 = mostra as cartas viradas para baixo (ex.: respondendo truco) */
    int destaqueDupla;      /* cartas dessa dupla ficam com borda dourada (resultado da rodada) */
    int mesaQuebrada;       /* 1 = a mesa quebrou nesta mão (depois que alguém aceitou um truco) */
    int animando;           /* 1 = a animação de quebra está rodando */
    int maoTipo;            /* qual mão bate na mesa: 0 = punho desenhado, 1 e 2 = fotos */
    float animT;            /* tempo (s) da animação de quebra */
    int podeTruco;          /* botão TRUCO habilitado neste turno? */
    char rotuloTruco[32];   /* "TRUCO!", "SEIS!" ou "DOZE!" */
    int cartaSolta;         /* carta arrastada até a mesa neste frame (-1 = nenhuma) */
    int acaoPedida;         /* botão clicado neste frame (UI_ACAO_...) */
    int assentosOk;         /* assento[] já foi preenchido? */
    char assento[4][50];    /* nomes na ordem do cadastro: 0 baixo, 1 esquerda, 2 cima, 3 direita */
    int assentoDupla[4];
    int assentoPers[4];     /* personagem sentado em cada cadeira (-1 = nenhum) */
    char nomeVez[50];       /* de quem é a vez (online: pode não ser o 1º da fila local) */
} UIJogo;

static UIJogo g_ui;
static char g_log[8][160];
static int g_log_n = 0;

static void ui_limpa_log(void) { g_log_n = 0; }

/* Mensagem curta no quadro de avisos (canto esquerdo da mesa) */
static void ui_msg(const char *fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (g_log_n == 8) {
        for (int i = 1; i < 8; i++) memcpy(g_log[i - 1], g_log[i], sizeof g_log[0]);
        g_log_n = 7;
    }
    snprintf(g_log[g_log_n++], sizeof g_log[0], "%s", buf);
}

static const char *ui_nome_aposta(int valor) {
    if (valor == 3) return "TRUCO";
    if (valor == 6) return "SEIS";
    if (valor == 12) return "DOZE";
    return "TRUCO";
}

/* "ana e beto" - nomes da dupla */
static void ui_nomes_dupla(tp_fila *f, int dupla, char *out, size_t n) {
    out[0] = 0;
    if (!f) return;
    tp_fila c = *f;
    tp_jogador j;
    int k = 0;
    while (!filaVazia(&c)) {
        removeFila(&c, &j);
        if (j.dupla == dupla) {
            char nome[60];
            est_capitaliza(j.nome, nome, sizeof nome);
            if (k > 0) strncat(out, " e ", n - strlen(out) - 1);
            strncat(out, nome, n - strlen(out) - 1);
            k++;
        }
    }
}

/* ===================================================================== */
/*                     AJUDA PARA A PARTIDA ONLINE                       */
/* ===================================================================== */
/* Pega na fila o jogador dono DESTE aparelho (só faz sentido no online). */
static int ui_meu_jogador(tp_jogador *saida) {
    if (!g_ui.fila || rede_lugar < 0 || rede_lugar >= REDE_LUGARES || !rede_nome[rede_lugar][0]) return 0;
    tp_fila c = *g_ui.fila;
    tp_jogador j;
    while (!filaVazia(&c)) {
        removeFila(&c, &j);
        if (strcmp(j.nome, rede_nome[rede_lugar]) == 0) { *saida = j; return 1; }
    }
    return 0;
}

/* Lugar (0..3) de quem está na vez agora */
static int ui_lugar_vez(void) {
    tp_jogador vez;
    if (!g_ui.fila || filaVazia(g_ui.fila)) return -1;
    topoFila(g_ui.fila, &vez);
    return rede_lugar_de(vez.nome);
}

/* Lugar do primeiro jogador da dupla na ordem da fila: é ele quem responde ao truco pelos dois.
 * Como a fila é igual nos quatro aparelhos, todos escolhem o mesmo. */
static int ui_lugar_da_dupla(tp_fila *f, int dupla) {
    if (!f) return -1;
    tp_fila c = *f;
    tp_jogador j;
    while (!filaVazia(&c)) {
        removeFila(&c, &j);
        if (j.dupla == dupla) return rede_lugar_de(j.nome);
    }
    return -1;
}

/* Volta para a página inicial de qualquer lugar do jogo (ESC, "Sair", queda de conexão) */
/* No Windows (MinGW) o longjmp comum tenta "desenrolar" a pilha e pode derrubar o jogo ao sair da partida;
 * os builtins do GCC só restauram a pilha, sem desenrolar. */
#if defined(_WIN32) && defined(__GNUC__)
static void *ui_voltar_menu[5];
#define UI_SETJMP(b)  __builtin_setjmp(b)
#define UI_LONGJMP(b) __builtin_longjmp((b), 1)
#else
static jmp_buf ui_voltar_menu;
#define UI_SETJMP(b)  setjmp(b)
#define UI_LONGJMP(b) longjmp((b), 1)
#endif
static int ui_voltar_armado = 0;

/* Quem deve responder a pergunta da vez (-1 = o jogador da vez). truco.h ajusta antes de perguntar. */
static int ui_lugar_resposta = -1;

static void ui_rede_abortar(void);   /* definida mais abaixo (precisa do ui_aviso) */

/* Lê a rede e devolve 1 quando chega a jogada esperada. Se alguém sumiu, encerra a partida. */
static int ui_rede_pega(int tipo, int lugar, int *v1, int *v2) {
    rede_bombear();
    if (rede_caiu) ui_rede_abortar();
    RedeAcao a;
    if (rede_colhe(tipo, lugar, &a)) { *v1 = a.v1; *v2 = a.v2; return 1; }
    return 0;
}

/* Nome bonitinho de um lugar da mesa */
static const char *ui_nome_lugar(int lugar) {
    static char n[60];
    if (lugar < 0 || lugar >= REDE_LUGARES || !rede_nome[lugar][0]) return "o outro jogador";
    est_capitaliza(rede_nome[lugar], n, sizeof n);
    return n;
}

/* ===================================================================== */
/*          LAYOUT: deitado (1280x720) x em pé (720x1280, celular)       */
/* ===================================================================== */
/* Painel das telas grandes (O que é Truco, VAR, Mural, Caderneta).
 * hRetrato = altura desejada quando o celular está em pé (0 = ocupar a tela toda). */
static Rectangle ui_painel_tela(float hRetrato) {
    if (EST_RETRATO) {
        float topo = 104; /* abaixo dos botões de música */
        float max = EST_ALTURA - topo - 24;
        float h = (hRetrato <= 0 || hRetrato > max) ? max : hRetrato;
        float y = (EST_ALTURA - h) / 2;
        if (y < topo) y = topo;
        return (Rectangle){14, y, EST_LARGURA - 28, h};
    }
    return (Rectangle){40, 84, 1200, 600};
}
static Rectangle ui_painel_grande(void) { return ui_painel_tela(0); }

/* ===================================================================== */
/*                          DESENHO DA MESA                              */
/* ===================================================================== */
#define UI_ACAO_CARTA  1   /* o jogador arrastou uma carta até a mesa */
#define UI_ACAO_TRUCO  2   /* botão TRUCO (ou SEIS / DOZE) */
#define UI_ACAO_ROUBAR 3   /* botão ROUBAR (tentar a sorte) */

#define UI_ANIM_HIT     0.55f  /* segundo em que o punho bate na mesa */
#define UI_ANIM_IMPACTO 0.72f  /* segundo em que a mesa cede e se parte */
#define UI_ANIM_DUR     2.6f   /* duração total da animação de quebra */

/* A rachadura que corta a mesa de cima a baixo (deslocamentos em pixels ao redor do centro).
 * São os mesmos números usados para cortar imagens/mesa_esq.png e imagens/mesa_dir.png. */
static const float ui_rachadura[13] = {0, -14, 10, -8, 16, -12, 6, -16, 9, -6, 13, -9, 4};

/* Tudo o que a mesa precisa saber para se desenhar */
static float ui_ease(float u) { if (u < 0) u = 0; if (u > 1) u = 1; return u * u * (3 - 2 * u); }

static Rectangle ui_rect_mesa(void) {
    float w = est_tex_mesa_ok ? (float)est_tex_mesa.width : 460.0f;
    float h = est_tex_mesa_ok ? (float)est_tex_mesa.height : 360.0f;
    if (EST_RETRATO) { /* em pé: mesa um pouco menor, mais para o meio da tela */
        w *= 0.85f;
        h *= 0.85f;
        return (Rectangle){(EST_LARGURA - w) / 2, 376, w, h};
    }
    return (Rectangle){EST_LARGURA / 2.0f - w / 2, 78, w, h};
}

/* Onde se solta a carta para jogá-la: o tampo da mesa e arredores */
static Rectangle ui_zona_mesa(void) {
    Rectangle m = ui_rect_mesa();
    return (Rectangle){m.x + 20, m.y - 20, m.width - 40, m.height * 0.75f};
}

static Rectangle ui_rect_carta_mao(int i, int n) {
    float w = EST_RETRATO ? 110 : 93, h = EST_RETRATO ? 154 : 130, gap = 18;
    float y = EST_RETRATO ? 918 : 586;
    float total = n * w + (n - 1) * gap;
    return (Rectangle){EST_LARGURA / 2.0f - total / 2 + i * (w + gap), y, w, h};
}

static void ui_badge_manilha(Rectangle r) {
    DrawCircle((int)(r.x + r.width - 4), (int)(r.y + 4), 13, EST_AMARELO);
    est_texto_neg_centro("M", r.x + r.width - 4, r.y - 6, 18, (Color){40, 25, 5, 255});
}

/* quanto as cartas já "caíram" depois que a mesa quebrou */
static float ui_queda(void) {
    if (g_ui.animando) return (g_ui.animT < UI_ANIM_IMPACTO) ? 0.0f : 170.0f * ui_ease((g_ui.animT - UI_ANIM_IMPACTO) / 0.7f);
    return g_ui.mesaQuebrada ? 170.0f : 0.0f;
}

/* tremor da mesa antes de quebrar */
static Vector2 ui_tremor(void) {
    if (!g_ui.animando || g_ui.animT < UI_ANIM_HIT || g_ui.animT >= UI_ANIM_IMPACTO) return (Vector2){0, 0};
    float t = g_ui.animT, amp = 9.0f;
    return (Vector2){sinf(t * 70.0f) * amp, cosf(t * 53.0f) * amp * 0.6f};
}

/* ---------- lascas de plástico que voam quando a mesa quebra ---------- */
typedef struct { float x, y, vx, vy, rot, giro, tam; } UILasca;
static UILasca ui_lascas[30];

static float ui_rnd(void) { return (float)rand() / (float)RAND_MAX; }

static void ui_gera_lascas(void) {
    Rectangle m = ui_rect_mesa();
    for (int i = 0; i < 30; i++) {
        float y = m.y + ui_rnd() * m.height * 0.85f;
        float k = (y - m.y) / m.height * 12.0f;
        int k0 = (int)k > 11 ? 11 : (int)k;
        float cx = m.x + m.width / 2 + ui_rachadura[k0] + (ui_rnd() - 0.5f) * 14;
        ui_lascas[i] = (UILasca){cx, y, (ui_rnd() - 0.5f) * 520, -80 - ui_rnd() * 380, ui_rnd() * 360, (ui_rnd() - 0.5f) * 900, 5 + ui_rnd() * 11};
    }
}

static void ui_desenha_lascas(float tt) {
    for (int i = 0; i < 30; i++) {
        UILasca *l = &ui_lascas[i];
        float px = l->x + l->vx * tt, py = l->y + l->vy * tt + 0.5f * 1000.0f * tt * tt;
        float fade = 1.0f - (tt - 1.1f) / 0.8f;
        if (fade <= 0 || py > 780) continue;
        if (fade > 1) fade = 1;
        float a = (l->rot + l->giro * tt) * 0.0174533f;
        Vector2 p1 = {px + cosf(a) * l->tam, py + sinf(a) * l->tam};
        Vector2 p2 = {px + cosf(a + 2.2f) * l->tam * 0.8f, py + sinf(a + 2.2f) * l->tam * 0.8f};
        Vector2 p3 = {px + cosf(a + 4.3f) * l->tam * 0.6f, py + sinf(a + 4.3f) * l->tam * 0.6f};
        est_tri(p1, p2, p3, (Color){238, 238, 236, (unsigned char)(255 * fade)});
    }
}

/* A mesa: inteira (com tremor e rachadura na animação) ou quebrada em duas metades */
static void ui_desenha_mesa(void) {
    Rectangle m = ui_rect_mesa();
    float t = g_ui.animando ? g_ui.animT : (g_ui.mesaQuebrada ? 99.0f : -1.0f);
    if (!est_tex_mesa_ok) { /* sem a imagem: mesa de feltro simples (só até quebrar) */
        if (t < UI_ANIM_IMPACTO) est_painel_cor((Rectangle){m.x, m.y + 40, m.width, m.height - 80}, (Color){22, 82, 52, 235}, EST_AMARELO);
        return;
    }
    Rectangle src = {0, 0, (float)est_tex_mesa.width, (float)est_tex_mesa.height};
    DrawCircle((int)(m.x + m.width / 2), (int)(m.y + m.height - 6), 0, WHITE); /* (sem efeito; mantém a ordem de desenho previsível) */
    if (t < UI_ANIM_IMPACTO) {
        Vector2 tr = ui_tremor();
        DrawTexturePro(est_tex_mesa, src, (Rectangle){m.x + tr.x, m.y + tr.y, m.width, m.height}, (Vector2){0, 0}, 0, WHITE);
        if (g_ui.animando && t > UI_ANIM_HIT) { /* o punho bate e a rachadura abre de cima para baixo */
            float p = (t - UI_ANIM_HIT) / 0.14f;
            if (p > 1) p = 1;
            int ate = (int)(p * 12.0f);
            for (int k = 0; k < ate && k < 12; k++) {
                Vector2 a = {m.x + tr.x + m.width / 2 + ui_rachadura[k], m.y + tr.y + k * m.height / 12.0f};
                Vector2 b = {m.x + tr.x + m.width / 2 + ui_rachadura[k + 1], m.y + tr.y + (k + 1) * m.height / 12.0f};
                DrawLineEx(a, b, 4, (Color){50, 45, 45, 255});
            }
        }
    } else {
        float u = ui_ease((t - UI_ANIM_IMPACTO) / 1.0f); /* t = 99 (mesa já quebrada) -> u = 1 */
        float ang = 28.0f * u, dx = 120.0f * u, dy = 200.0f * u;
        float oxE = 0.15f * m.width, oxD = 0.85f * m.width;
        DrawTexturePro(est_tex_mesa_e, src, (Rectangle){m.x + oxE - dx, m.y + m.height + dy, m.width, m.height}, (Vector2){oxE, m.height}, -ang, WHITE);
        DrawTexturePro(est_tex_mesa_d, src, (Rectangle){m.x + oxD + dx, m.y + m.height + dy, m.width, m.height}, (Vector2){oxD, m.height}, ang, WHITE);
    }
    if (g_ui.animando && t >= UI_ANIM_IMPACTO) {
        float tt = t - UI_ANIM_IMPACTO;
        ui_desenha_lascas(tt);
        if (tt < 0.9f) { /* poeira */
            for (int i = 0; i < 6; i++) {
                float px = m.x + m.width / 2 + (i - 2.5f) * 46 + ui_rachadura[i * 2], py = m.y + m.height * (0.15f + 0.14f * i);
                DrawCircle((int)px, (int)py, 22 + 70 * tt, (Color){225, 225, 220, (unsigned char)(95 * (1 - tt / 0.9f))});
            }
        }
    }
}

/* A mão que desce do alto da tela e bate na mesa (desenhada com formas simples) */
static void ui_desenha_punho(void) {
    if (!g_ui.animando) return;
    Rectangle m = ui_rect_mesa();
    float yImp = m.y + 0.30f * m.height; /* altura em que a mão bate no tampo (acompanha a mesa) */
    float t = g_ui.animT, y;
    if (t < UI_ANIM_HIT) { float u = t / UI_ANIM_HIT; y = -330.0f + (330.0f + yImp) * u * u; }            /* cai acelerando */
    else if (t < UI_ANIM_HIT + 0.18f) y = yImp;                                                          /* fica no impacto */
    else { float u = (t - UI_ANIM_HIT - 0.18f) / 0.55f; if (u > 1) u = 1; y = yImp - 600.0f * ui_ease(u); } /* sobe e sai */
    if (y < -320) return;
    float cx = m.x + 0.485f * m.width;
    Color pele = {226, 172, 132, 255}, sombra = {170, 115, 82, 255}, manga = {42, 40, 52, 255};
    /* sombra no tampo, crescendo conforme a mão desce */
    if (t < UI_ANIM_HIT) DrawCircle((int)cx, (int)(m.y + 0.2f * m.height), 20 + 70 * (t / UI_ANIM_HIT), (Color){0, 0, 0, (unsigned char)(90 * (t / UI_ANIM_HIT))});
    int tp = g_ui.maoTipo;
    if (tp >= 1 && tp <= 2 && est_tex_mao_ok[tp - 1]) { /* mão de foto: o ponto de contato (pivô) é a ponta dos dedos / palma */
        static const float pivx[2] = {135, 215}, pivy[2] = {175, 175}, esc[2] = {0.85f, 1.15f}, rot[2] = {212, 176};
        Texture2D tx = est_tex_mao[tp - 1];
        float s = esc[tp - 1];
        DrawTexturePro(tx, (Rectangle){0, 0, (float)tx.width, (float)tx.height},
                       (Rectangle){cx, y - 70, tx.width * s, tx.height * s}, (Vector2){pivx[tp - 1] * s, pivy[tp - 1] * s}, rot[tp - 1], WHITE);
        goto ondas;
    }
    /* braço (manga de paletó + punho da camisa) */
    DrawRectangle((int)cx - 62, (int)y - 520, 124, 400, manga);
    DrawRectangle((int)cx - 66, (int)y - 126, 132, 34, (Color){240, 240, 235, 255});
    /* costas da mão e os quatro dedos fechados */
    DrawRectangleRounded((Rectangle){cx - 66, y - 96, 132, 110}, 0.35f, 8, pele);
    for (int i = 0; i < 4; i++) {
        float fx = cx - 49.5f + i * 33.0f;
        DrawRectangleRounded((Rectangle){fx - 16, y - 20, 32, 52}, 0.5f, 8, pele);
        DrawLineEx((Vector2){fx - 16, y - 20}, (Vector2){fx - 16, y + 10}, 2, sombra);
        DrawCircle((int)fx, (int)y + 10, 5, sombra); /* unha */
    }
    /* polegar na lateral */
    DrawRectangleRounded((Rectangle){cx + 54, y - 46, 30, 66}, 0.5f, 8, pele);
    DrawLineEx((Vector2){cx - 66, y - 92}, (Vector2){cx + 66, y - 92}, 3, sombra);
    ondas:
    /* ondas do impacto */
    if (t >= UI_ANIM_HIT && t < UI_ANIM_HIT + 0.3f) {
        float u = (t - UI_ANIM_HIT) / 0.3f;
        for (int k = 0; k < 2; k++)
            DrawCircle((int)cx, (int)(y + 28), 40 + 140 * u + k * 38, (Color){255, 255, 255, (unsigned char)(70 * (1 - u))});
    }
}

/* Cadeiras: 0 = baixo, 1 = esquerda, 2 = cima, 3 = direita (parceiros ficam um de frente para o outro) */
static int ui_cartas_restantes(const char *nome) {
    if (!g_ui.fila) return 0;
    tp_fila c = *g_ui.fila;
    tp_jogador j;
    while (!filaVazia(&c)) {
        removeFila(&c, &j);
        if (strcmp(j.nome, nome) == 0) return j.cartasRestantes;
    }
    return 0;
}

/* Balão de fala em cima do personagem: cx = centro, base = y da ponta do balão */
static void ui_balao(float cx, float base, const char *txt) {
    float w = est_largura_neg(txt, 16) + 26;
    if (w < 56) w = 56;
    Rectangle r = {cx - w / 2, base - 32, w, 28};
    DrawRectangleRounded((Rectangle){r.x - 2, r.y - 2, r.width + 4, r.height + 4}, 0.5f, 8, (Color){30, 22, 12, 255});
    DrawRectangleRounded(r, 0.5f, 8, (Color){255, 252, 240, 255});
    est_tri((Vector2){cx - 8, r.y + r.height - 1}, (Vector2){cx + 8, r.y + r.height - 1}, (Vector2){cx, base + 2}, (Color){30, 22, 12, 255});
    est_tri((Vector2){cx - 6, r.y + r.height - 1}, (Vector2){cx + 6, r.y + r.height - 1}, (Vector2){cx, base - 2}, (Color){255, 252, 240, 255});
    est_texto_neg_centro(txt, cx, r.y + 4, 16, (Color){40, 28, 14, 255});
}

/* Cadeiras nos cantos da mesa: 0 = embaixo/esquerda, 1 = em cima/esquerda, 2 = em cima/direita, 3 = embaixo/direita.
 * (ordem de jogo no sentido horário; parceiros ficam em cantos opostos) */
#define UI_PERS_ALTURA 190.0f

static void ui_assento(int s, int vez) {
    /* centro e chão do personagem: deitado = em volta da mesa; em pé = dois de cada lado */
    static const float cxD[4] = {330, 330, 950, 950}, peD[4] = {540, 288, 288, 540};
    static const float cxR[4] = {72, 72, 648, 648},   peR[4] = {820, 580, 580, 820};
    const float *cx = EST_RETRATO ? cxR : cxD, *pe = EST_RETRATO ? peR : peD;
    const float altP = EST_RETRATO ? 180.0f : UI_PERS_ALTURA;
    if (!g_ui.assentosOk) return;
    char nome[60];
    est_capitaliza(g_ui.assento[s], nome, sizeof nome);
    Color cd = est_cor_dupla(g_ui.assentoDupla[s]);
    int p = g_ui.assentoPers[s];
    int tem = p >= 0 && p < PERS_N && pers[p].cadeira_ok;

    /* o personagem (pula quando a mesa quebra) */
    float hop = 0;
    if (g_ui.animando && g_ui.animT >= UI_ANIM_HIT && g_ui.animT < UI_ANIM_HIT + 0.5f)
        hop = -22.0f * sinf((g_ui.animT - UI_ANIM_HIT) / 0.5f * 3.14159f);
    float topo = pe[s] - altP;
    if (tem) {
        Texture2D tx = pers[p].cadeira;
        float esc = altP / (float)tx.height, w = tx.width * esc;
        if (vez) { /* destaque: quem está na vez */
            Rectangle h = {cx[s] - w / 2 - 8, topo - 6, w + 16, altP + 12};
            DrawRectangleRounded(h, 0.15f, 8, (Color){242, 194, 48, 60});
            DrawRectangleLinesEx(h, 3, (Color){242, 194, 48, 200});
        }
        DrawTexturePro(tx, (Rectangle){0, 0, (float)tx.width, (float)tx.height},
                       (Rectangle){cx[s] - w / 2, topo + hop, w, altP}, (Vector2){0, 0}, 0.0f, WHITE);
        if (pers_falando_agora() == p && g_ui.assentoPers[s] == p) { /* balão de fala */
            char rot[48];
            if (pers_fala_rotulo[0]) snprintf(rot, sizeof rot, "%s", pers_fala_rotulo);
            else { int pts = ((int)(GetTime() * 4)) % 3 + 1; snprintf(rot, sizeof rot, "%.*s", pts, "..."); }
            ui_balao(cx[s], topo + hop + 8, rot);
        }
    }

    /* plaquinha com o nome (e as cartas viradas dos outros jogadores) */
    float w = est_largura_neg(nome, 17) + 40;
    if (w < 130) w = 130;
    if (w > 190) w = 190;
    int n = vez ? 0 : ui_cartas_restantes(g_ui.assento[s]); /* quem está jogando mostra a mão de verdade */
    float h = n > 0 ? 58 : 32;
    Rectangle r = {cx[s] - w / 2, pe[s] + 6, w, h};
    if (vez) DrawRectangleRounded((Rectangle){r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 0.35f, 8, (Color){242, 194, 48, 235});
    DrawRectangleRounded(r, 0.35f, 8, (Color){22, 17, 14, 230});
    DrawCircle((int)(r.x + 16), (int)(r.y + 16), 7, cd);
    BeginScissorMode((int)r.x + 28, (int)r.y, (int)r.width - 34, 32);
    est_texto_neg(nome, r.x + 30, r.y + 6, 17, EST_CREME);
    EndScissorMode();
    for (int k = 0; k < n; k++)
        est_carta((Rectangle){cx[s] - (n * 26 - 6) / 2.0f + k * 26, r.y + 33, 20, 20}, (carta){0, ' '}, EST_CARTA_BAIXO);
}

/* Mão do jogador da vez. modo 0: só mostra | 1: clique escolhe a carta | 2: arrastar até a mesa */
static int ui_drag_idx = -1;
static Vector2 ui_drag_dx;

static int ui_desenha_mao(tp_jogador *vez, int modo) {
    int clicada = -1, n = vez->cartasRestantes;
    Vector2 m = GetMousePosition();
    char nome[60], tmp[200];
    est_capitaliza(vez->nome, nome, sizeof nome);
    if (g_ui.esconderMao)  snprintf(tmp, sizeof tmp, "Cartas de %s (escondidas)", nome);
    else if (modo == 2)    snprintf(tmp, sizeof tmp, "Cartas de %s  -  arraste uma carta até a mesa", nome);
    else                   snprintf(tmp, sizeof tmp, "Cartas de %s", nome);
    float lw = est_largura_neg(tmp, 16) + 28;
    float lcx = EST_LARGURA / 2.0f, ly = EST_RETRATO ? 890 : 560;
    DrawRectangleRounded((Rectangle){lcx - lw / 2, ly, lw, 24}, 0.5f, 8, (Color){22, 17, 14, 200});
    est_texto_neg_centro(tmp, lcx, ly + 3, 16, EST_CREME);

    if (modo != 2 || ui_drag_idx >= n) ui_drag_idx = -1;
    for (int i = 0; i < n; i++) {
        Rectangle r = ui_rect_carta_mao(i, n);
        if (i == ui_drag_idx) { est_carta(r, (carta){0, ' '}, EST_CARTA_VAZIA); continue; }
        int sobre = modo != 0 && ui_drag_idx < 0 && CheckCollisionPointRec(m, r);
        if (sobre) {
            r.y -= 14;
            est_hover = 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (modo == 1) clicada = i;
                else { ui_drag_idx = i; ui_drag_dx = (Vector2){m.x - r.x, m.y - r.y}; }
            }
        }
        int fl = g_ui.esconderMao ? EST_CARTA_BAIXO : 0;
        if (sobre) fl |= EST_CARTA_DESTAQUE;
        est_carta(r, vez->mao[i], fl);
        if (!g_ui.esconderMao && g_ui.manilha && vez->mao[i].numero == g_ui.manilha->numero) ui_badge_manilha(r);
        if (modo == 1) {
            snprintf(tmp, sizeof tmp, "%d", i + 1);
            est_texto_centro(tmp, r.x + r.width / 2, r.y - 22, 16, EST_CINZA);
        }
    }

    if (modo == 2 && ui_drag_idx >= 0) { /* carta na mão do jogador: segue o mouse */
        Rectangle z = ui_zona_mesa();
        Rectangle r = ui_rect_carta_mao(ui_drag_idx, n);
        r.x = m.x - ui_drag_dx.x;
        r.y = m.y - ui_drag_dx.y;
        Vector2 c = {r.x + r.width / 2, r.y + r.height / 2};
        int dentro = CheckCollisionPointRec(c, z);
        DrawRectangleRounded(z, 0.08f, 8, (Color){242, 194, 48, (unsigned char)(dentro ? 70 : 28)});
        DrawRectangleLinesEx(z, 3, (Color){242, 194, 48, (unsigned char)(dentro ? 235 : 120)});
        est_texto_neg_centro("Solte a carta aqui", z.x + z.width / 2, z.y + z.height - 34, 22, EST_AMARELO);
        est_carta(r, vez->mao[ui_drag_idx], EST_CARTA_DESTAQUE);
        if (g_ui.manilha && vez->mao[ui_drag_idx].numero == g_ui.manilha->numero) ui_badge_manilha(r);
        est_hover = 1;
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (dentro) g_ui.cartaSolta = ui_drag_idx;
            ui_drag_idx = -1;
        } else if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            ui_drag_idx = -1;
        }
    }
    return clicada;
}

/* Desenha o jogo inteiro, em tela cheia: o fundo aparece o tempo todo, com a mesa no centro e os
 * jogadores em volta. modo: 0 = só mostra | 1 = escolher carta clicando | 2 = turno (arrastar + botões).
 * Devolve o índice da carta clicada (modo 1) ou -1. */
static int ui_desenha_jogo(int modo) {
    int clicada = -1;
    if (!g_ui.ativo) { est_jogo_escuro = 85; return -1; }
    int quebrada = g_ui.mesaQuebrada || (g_ui.animando && g_ui.animT >= UI_ANIM_IMPACTO);
    est_jogo_escuro = quebrada ? 22 : 85; /* mesa quebrada: o fundo fica bem mais evidente */
    Color fundoP = (Color){22, 17, 14, (unsigned char)(quebrada ? 125 : 195)};
    char tmp[200];

    /* --- painéis de informação: coluna à esquerda (deitado) ou faixas no topo (em pé) --- */
    int rt = EST_RETRATO;
    Rectangle pInfo = rt ? (Rectangle){12, 210, 696, 40}  : (Rectangle){12, 10, 200, 62};
    Rectangle pPlac = rt ? (Rectangle){12, 108, 340, 96}  : (Rectangle){12, 82, 200, 96};
    Rectangle pVira = rt ? (Rectangle){360, 108, 348, 96} : (Rectangle){12, 188, 200, 128};
    Rectangle log   = rt ? (Rectangle){12, 256, 696, 100} : (Rectangle){12, 326, 200, 190};

    est_painel_cor(pInfo, fundoP, EST_AMARELO);
    snprintf(tmp, sizeof tmp, "Mão %d  -  Rodada %d/3", g_ui.mao, g_ui.rodada);
    est_texto_neg(tmp, pInfo.x + 12, pInfo.y + 6, 17, EST_CREME);
    snprintf(tmp, sizeof tmp, "A mão vale %d ponto(s)", g_ui.valorMao ? *g_ui.valorMao : 1);
    if (rt) est_texto_direita(tmp, pInfo.x + pInfo.width - 12, pInfo.y + 8, 16, EST_AMARELO);
    else    est_texto(tmp, pInfo.x + 12, pInfo.y + 32, 16, EST_AMARELO);

    est_painel_cor(pPlac, fundoP, EST_AMARELO);
    DrawLine((int)(pPlac.x + pPlac.width / 2), (int)pPlac.y + 8,
             (int)(pPlac.x + pPlac.width / 2), (int)(pPlac.y + pPlac.height - 8), (Color){255, 255, 255, 60});
    for (int d = 1; d <= 2; d++) {
        char nomes[160];
        ui_nomes_dupla(g_ui.fila, d, nomes, sizeof nomes);
        float cxd = pPlac.x + pPlac.width * (d == 1 ? 0.25f : 0.75f), lwd = pPlac.width * 0.46f;
        snprintf(tmp, sizeof tmp, "Dupla %d", d);
        est_texto_neg_centro(tmp, cxd, pPlac.y + 4, 15, est_cor_dupla(d));
        BeginScissorMode((int)(cxd - lwd / 2), (int)pPlac.y + 22, (int)lwd, 16);
        est_texto_centro(nomes, cxd, pPlac.y + 22, 11, EST_CREME);
        EndScissorMode();
        snprintf(tmp, sizeof tmp, "%d", g_ui.placar ? g_ui.placar[d - 1] : 0);
        est_texto_neg_centro(tmp, cxd, pPlac.y + 40, 44, EST_CREME);
    }

    est_painel_cor(pVira, fundoP, EST_AMARELO);
    est_texto_neg("VIRA", pVira.x + 12, pVira.y + 6, 15, EST_AMARELO);
    if (g_ui.vira) {
        char rot[4];
        if (rt) { /* em pé: carta menor, com a manilha ao lado */
            est_carta((Rectangle){pVira.x + 14, pVira.y + 26, 44, 58}, *g_ui.vira, 0);
            est_texto("Manilha:", pVira.x + 72, pVira.y + 36, 15, EST_CREME);
            if (g_ui.manilha) est_texto_neg(est_rotulo_carta(g_ui.manilha->numero, rot), pVira.x + 152, pVira.y + 22, 42, EST_AMARELO);
        } else {
            est_carta((Rectangle){pVira.x + 16, pVira.y + 28, 68, 95}, *g_ui.vira, 0);
            est_texto("Manilha:", pVira.x + 100, pVira.y + 38, 15, EST_CREME);
            if (g_ui.manilha) est_texto_neg(est_rotulo_carta(g_ui.manilha->numero, rot), pVira.x + 104, pVira.y + 58, 40, EST_AMARELO);
        }
    }

    est_painel_cor(log, fundoP, EST_AMARELO);
    est_texto_neg("AVISOS", log.x + 12, log.y + 6, 14, EST_AMARELO);
    {
        float yy = log.y + log.height - 8;
        BeginScissorMode((int)log.x + 6, (int)log.y + 26, (int)log.width - 12, (int)log.height - 32);
        for (int i = g_log_n - 1; i >= 0; i--) {
            float h = est_quebra(g_log[i], 0, 0, log.width - 32, 13, EST_CREME, 0);
            yy -= h + 4;
            if (yy < log.y + 20) break;
            est_quebra(g_log[i], log.x + 14, yy, log.width - 32, 13, (i == g_log_n - 1) ? EST_CREME : EST_CINZA, 1);
        }
        EndScissorMode();
    }
#ifdef TRUCO_TOQUE
    est_texto("Botão \"Voltar\" = menu", 14, EST_ALTURA - 22, 14, (Color){255, 255, 255, 170});
#else
    est_texto("ESC = menu", 14, EST_ALTURA - 22, 14, (Color){255, 255, 255, 170});
#endif

    /* --- a mesa e o que está em cima dela --- */
    ui_desenha_mesa();
    Rectangle tb = ui_rect_mesa();
    Vector2 tr = ui_tremor();
    float queda = ui_queda();
    float cw = rt ? 56 : 64, ch = rt ? 78 : 90, gap = rt ? 8 : 10;
    float x0 = tb.x + 0.485f * tb.width - (4 * cw + 3 * gap) / 2 + tr.x;
    float y0 = tb.y + 0.17f * tb.height - ch / 2 + tr.y + queda;
    for (int i = 0; i < 4; i++) {
        Rectangle r = {x0 + i * (cw + gap), y0, cw, ch};
        int jogou = g_ui.mesa && g_ui.mesa[i].cartaJogada.numero != 0;
        if (jogou) {
            int fl = (g_ui.destaqueDupla != 0 && g_ui.mesa[i].dupla == g_ui.destaqueDupla) ? EST_CARTA_DESTAQUE : 0;
            est_carta(r, g_ui.mesa[i].cartaJogada, fl);
            if (g_ui.manilha && g_ui.mesa[i].cartaJogada.numero == g_ui.manilha->numero) ui_badge_manilha(r);
            char nome[60];
            est_capitaliza(g_ui.mesa[i].jogador, nome, sizeof nome);
            Color cd = est_cor_dupla(g_ui.mesa[i].dupla);
            float nw = est_largura_neg(nome, 12) + 14;
            if (nw > cw + 8) nw = cw + 8;
            DrawRectangleRounded((Rectangle){r.x + cw / 2 - nw / 2, r.y + ch + 6, nw, 17}, 0.5f, 8, cd);
            BeginScissorMode((int)(r.x + cw / 2 - nw / 2) + 3, (int)(r.y + ch + 6), (int)nw - 6, 17);
            est_texto_neg(nome, r.x + cw / 2 - nw / 2 + 7, r.y + ch + 8, 12, (Color){25, 20, 15, 255});
            EndScissorMode();
        } else {
            est_carta(r, (carta){0, ' '}, EST_CARTA_VAZIA);
            snprintf(tmp, sizeof tmp, "%dº", i + 1);
            est_texto_centro(tmp, r.x + cw / 2, r.y + ch / 2 - 10, 20, (Color){0, 0, 0, 90});
        }
    }

    /* --- jogadores em volta da mesa --- */
    tp_jogador vez;
    int temVez = g_ui.fila && !filaVazia(g_ui.fila);
    if (temVez) topoFila(g_ui.fila, &vez);
    const char *daVez = g_ui.nomeVez[0] ? g_ui.nomeVez : (temVez ? vez.nome : "");
    for (int s = 0; s < 4; s++)
        ui_assento(s, daVez[0] && g_ui.assentosOk && strcmp(g_ui.assento[s], daVez) == 0);

    ui_desenha_punho();

    /* --- mão do jogador da vez (+ botões do turno) --- */
    /* No online cada aparelho mostra as cartas do SEU dono, nunca as de quem está jogando. */
    if (temVez) {
        tp_jogador minha;
        if (rede_on && ui_meu_jogador(&minha)) { g_ui.esconderMao = 0; clicada = ui_desenha_mao(&minha, modo); }
        else clicada = ui_desenha_mao(&vez, modo);
    }
    if (modo == 2) {
        Rectangle bRoubar = rt ? (Rectangle){36, 1092, 312, 100}  : (Rectangle){1040, 566, 228, 62};
        Rectangle bTruco   = rt ? (Rectangle){372, 1092, 312, 100} : (Rectangle){1040, 640, 228, 62};
        if (est_botao_ex(bRoubar, "ROUBAR", rt ? 32 : 26, (Color){110, 70, 150, 255}, 1)) g_ui.acaoPedida = UI_ACAO_ROUBAR;
        if (est_botao_ex(bTruco, g_ui.rotuloTruco, rt ? 34 : 28, (Color){205, 60, 40, 255}, g_ui.podeTruco)) g_ui.acaoPedida = UI_ACAO_TRUCO;
    }

    /* flash do impacto */
    if (g_ui.animando && g_ui.animT >= UI_ANIM_HIT && g_ui.animT < UI_ANIM_HIT + 0.22f)
        DrawRectangle(0, 0, EST_LARGURA, EST_ALTURA, (Color){255, 255, 255, (unsigned char)(150 * (1.0f - (g_ui.animT - UI_ANIM_HIT) / 0.22f))});
    return clicada;
}

/* ===================================================================== */
/*                  PAINEL DE PERGUNTAS (direita da mesa)                */
/* ===================================================================== */
static Rectangle ui_rect_prompt(float conteudo) {
    float h = conteudo + 34;
    if (EST_RETRATO) { /* em pé: faixa larga no alto (não cobre as cartas nem os botões) */
        if (h > 460) h = 460;
        return (Rectangle){30, g_ui.ativo ? 256 : (EST_ALTURA - h) / 2, EST_LARGURA - 60, h};
    }
    if (g_ui.ativo) {
        if (h > 450) h = 450;
        return (Rectangle){1056, 96, 216, h};
    }
    float w = 460;
    return (Rectangle){(EST_LARGURA - w) / 2, (EST_ALTURA - h) / 2, w, h};
}

/* largura usada para medir o texto do painel de perguntas */
static float ui_larg_prompt(void) { return EST_RETRATO ? (EST_LARGURA - 60) : (g_ui.ativo ? 216 : 460); }

/* Lista de botões. Retorna o índice escolhido (0..n-1). Também aceita as teclas 1..9. */
static int ui_escolha(const char *titulo, const char **ops, int n) {
#ifdef TRUCO_REDE
    if (rede_on) {
        int lugar = ui_lugar_resposta >= 0 ? ui_lugar_resposta : ui_lugar_vez();
        int meu = (lugar == rede_lugar), enviei = 0;
        for (;;) {
            float bh = 46, bg = 10, w = ui_larg_prompt();
            char espera[200];
            snprintf(espera, sizeof espera, "%s\n\nEsperando %s responder...", titulo, ui_nome_lugar(lugar));
            const char *txt = (meu && !enviei) ? titulo : espera;
            float th = est_quebra(txt, 0, 0, w - 32, 19, EST_CREME, 0);
            Rectangle p = ui_rect_prompt(th + 14 + ((meu && !enviei) ? n * (bh + bg) : 0));
            int sel = -1;
            est_begin();
            ui_desenha_jogo(0);
            est_painel(p);
            est_quebra(txt, p.x + 16, p.y + 14, p.width - 32, 19, EST_CREME, 1);
            if (meu && !enviei) {
                for (int i = 0; i < n; i++) {
                    Rectangle b = {p.x + 16, p.y + 14 + th + 14 + i * (bh + bg), p.width - 32, bh};
                    Color c = (Color){70, 58, 50, 255};
                    if (i == 0) c = EST_VERDE;
                    if (n > 1 && i == 1 && strncmp(ops[i], "Correr", 6) == 0) c = EST_VERMELHO;
                    if (est_botao(b, ops[i], 19, c)) sel = i;
                }
                for (int i = 0; i < n && i < 9; i++) if (IsKeyPressed(KEY_ONE + i)) sel = i;
            }
            est_end();
            if (sel >= 0) { rede_manda_acao(REDE_ESCOLHA, sel, 0); enviei = 1; }
            int v1, v2;
            if (ui_rede_pega(REDE_ESCOLHA, lugar, &v1, &v2)) {
                if (v1 < 0) v1 = 0;
                if (v1 >= n) v1 = n - 1;
                return v1;
            }
        }
    }
#endif
    for (;;) {
        float bh = 46, bg = 10;
        float w = ui_larg_prompt();
        float th = est_quebra(titulo, 0, 0, w - 32, 19, EST_CREME, 0);
        Rectangle p = ui_rect_prompt(th + 14 + n * (bh + bg));
        int sel = -1;
        est_begin();
        ui_desenha_jogo(0);
        est_painel(p);
        est_quebra(titulo, p.x + 16, p.y + 14, p.width - 32, 19, EST_CREME, 1);
        for (int i = 0; i < n; i++) {
            Rectangle b = {p.x + 16, p.y + 14 + th + 14 + i * (bh + bg), p.width - 32, bh};
            Color c = (Color){70, 58, 50, 255};
            if (i == 0) c = EST_VERDE;
            if (n > 1 && i == 1 && strncmp(ops[i], "Correr", 6) == 0) c = EST_VERMELHO;
            if (est_botao(b, ops[i], 19, c)) sel = i;
        }
        for (int i = 0; i < n && i < 9; i++)
            if (IsKeyPressed(KEY_ONE + i)) sel = i;
        est_end();
        if (sel >= 0) return sel;
    }
}

/* Mensagem com botão OK */
static void ui_aviso(const char *fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
#ifdef TRUCO_REDE
    /* No online ninguém pode ficar esperando os outros três clicarem em OK: o aviso aparece,
     * mostra uma barrinha de tempo e sai sozinho (dá para pular com um clique). */
    if (rede_on) {
        double t0 = GetTime();
        double dur = 2.2 + 0.035 * (double)strlen(buf);
        if (dur > 6.0) dur = 6.0;
        for (;;) {
            float w = ui_larg_prompt();
            float th = est_quebra(buf, 0, 0, w - 32, 20, EST_CREME, 0);
            Rectangle p = ui_rect_prompt(th + 14 + 22);
            double passou = GetTime() - t0;
            est_begin();
            ui_desenha_jogo(0);
            est_painel(p);
            est_quebra(buf, p.x + 16, p.y + 14, p.width - 32, 20, EST_CREME, 1);
            float bx = p.x + 16, by = p.y + 14 + th + 10, bw = p.width - 32;
            DrawRectangleRounded((Rectangle){bx, by, bw, 5}, 1.0f, 6, (Color){255, 255, 255, 55});
            DrawRectangleRounded((Rectangle){bx, by, bw * (float)(passou / dur), 5}, 1.0f, 6, EST_AMARELO);
            int pular = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
            est_end();
            rede_bombear();                 /* não perde o que chega enquanto o aviso está na tela */
            if (passou >= dur || pular) return;
        }
    }
#endif
    for (;;) {
        float w = ui_larg_prompt();
        float th = est_quebra(buf, 0, 0, w - 32, 20, EST_CREME, 0);
        Rectangle p = ui_rect_prompt(th + 14 + 46 + 10);
        int ok = 0;
        est_begin();
        ui_desenha_jogo(0);
        est_painel(p);
        est_quebra(buf, p.x + 16, p.y + 14, p.width - 32, 20, EST_CREME, 1);
        if (est_botao((Rectangle){p.x + 16, p.y + 14 + th + 14, p.width - 32, 46}, "OK", 20, EST_VERDE)) ok = 1;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) ok = 1;
        est_end();
        if (ok) return;
    }
}

/* Alguém fechou o jogo no meio da partida: não dá para continuar com três. */
static void ui_rede_abortar(void) {
    char quem[60];
    snprintf(quem, sizeof quem, "%s", rede_caiu_nome[0] ? rede_caiu_nome : "Um jogador");
    rede_on = 0;                 /* a partir daqui tudo volta a ser tela local */
    rede_caiu = 0;
    rede_fechar();
    est_capitaliza(quem, quem, sizeof quem);
    ui_aviso("%s saiu da partida.\nSem os quatro na mesa o jogo não tem como continuar.", quem);
    if (ui_voltar_armado) UI_LONGJMP(ui_voltar_menu);
}

/* Escolher uma carta da mão clicando nela (ou digitando 1, 2, 3). Retorna 0..n-1, ou -1 se cancelar. */
static int ui_escolha_carta(const char *titulo, int permiteCancelar) {
#ifdef TRUCO_REDE
    if (rede_on) {
        int lugar = ui_lugar_vez(), meu = (lugar == rede_lugar), enviei = 0;
        for (;;) {
            float w = ui_larg_prompt();
            char espera[220];
            snprintf(espera, sizeof espera, "%s está tentando a sorte...", ui_nome_lugar(lugar));
            const char *txt = (meu && !enviei) ? titulo : espera;
            float th = est_quebra(txt, 0, 0, w - 32, 19, EST_CREME, 0);
            Rectangle p = ui_rect_prompt(th + 14 + ((meu && !enviei) ? (permiteCancelar ? 56 : 24) : 4));
            int sel = -1;
            est_begin();
            int c = ui_desenha_jogo((meu && !enviei) ? 1 : 0);
            est_painel(p);
            est_quebra(txt, p.x + 16, p.y + 14, p.width - 32, 19, EST_CREME, 1);
            if (meu && !enviei) {
                est_texto("Clique em uma carta.", p.x + 16, p.y + 14 + th + 6, 16, EST_CINZA);
                if (c >= 0) sel = c;
                if (permiteCancelar &&
                    est_botao((Rectangle){p.x + 16, p.y + 14 + th + 34, p.width - 32, 42}, "Cancelar", 18, EST_VERMELHO))
                    sel = -2;
                tp_jogador minha;
                if (ui_meu_jogador(&minha))
                    for (int i = 0; i < minha.cartasRestantes && i < 9; i++)
                        if (IsKeyPressed(KEY_ONE + i)) sel = i;
            }
            est_end();
            if (sel != -1) { rede_manda_acao(REDE_CARTA, sel == -2 ? -1 : sel, 0); enviei = 1; }
            int v1, v2;
            if (ui_rede_pega(REDE_CARTA, lugar, &v1, &v2)) return v1;
        }
    }
#endif
    for (;;) {
        float w = ui_larg_prompt();
        float th = est_quebra(titulo, 0, 0, w - 32, 19, EST_CREME, 0);
        Rectangle p = ui_rect_prompt(th + 14 + (permiteCancelar ? 56 : 24));
        int sel = -1;
        est_begin();
        int c = ui_desenha_jogo(1);
        est_painel(p);
        est_quebra(titulo, p.x + 16, p.y + 14, p.width - 32, 19, EST_CREME, 1);
        est_texto("Clique em uma carta.", p.x + 16, p.y + 14 + th + 6, 16, EST_CINZA);
        if (c >= 0) sel = c;
        if (permiteCancelar &&
            est_botao((Rectangle){p.x + 16, p.y + 14 + th + 34, p.width - 32, 42}, "Cancelar", 18, EST_VERMELHO))
            sel = -2;
        if (g_ui.fila && !filaVazia(g_ui.fila)) {
            tp_jogador vez;
            topoFila(g_ui.fila, &vez);
            for (int i = 0; i < vez.cartasRestantes && i < 9; i++)
                if (IsKeyPressed(KEY_ONE + i)) sel = i;
        }
        est_end();
        if (sel == -2) return -1;
        if (sel >= 0) return sel;
    }
}

/* ===================================================================== */
/*        TURNO (arrastar carta / TRUCO / ROUBAR), QUEBRA DA MESA        */
/* ===================================================================== */
/* Mostra um jogador: nome na tela por 2 segundos e depois a mão dele (cartas abertas) por 3 segundos. */
static void ui_preview_jogador(const tp_jogador *j) {
    char nm[60];
    est_capitaliza(j->nome, nm, sizeof nm);
    int antes = g_ui.esconderMao;
    g_ui.esconderMao = 1; /* a mão desenhada embaixo fica virada */
    double ini = GetTime();
    while (GetTime() - ini < 5.0) {
        double t = GetTime() - ini;
        int mostra = (t >= 2.0);
        est_begin();
        ui_desenha_jogo(0);
        float pw = EST_RETRATO ? EST_LARGURA - 40.0f : 560.0f, ph = mostra ? 290 : 170;
        Rectangle pn = {(EST_LARGURA - pw) / 2, (EST_ALTURA - ph) / 2 - 30, pw, ph};
        est_painel(pn);
        float cx = pn.x + pn.width / 2;
        est_texto_neg_centro(nm, cx, pn.y + 18, 54, EST_AMARELO);
        char tt[60];
        snprintf(tt, sizeof tt, "Dupla %d", j->dupla);
        est_texto_centro(tt, cx, pn.y + 84, 20, EST_CINZA);
        if (!mostra) {
            est_texto_centro("Prepare-se para ver a sua mão...", cx, pn.y + 118, 20, EST_CREME);
        } else {
            int n = j->cartasRestantes < 3 ? j->cartasRestantes : 3;
            for (int k = 0; k < n; k++) {
                Rectangle r = {cx - (n * 96 - 12) / 2.0f + k * 96, pn.y + 116, 84, 122};
                est_carta(r, j->mao[k], 0);
                if (g_ui.manilha && j->mao[k].numero == g_ui.manilha->numero) ui_badge_manilha(r);
            }
            snprintf(tt, sizeof tt, "%d", 5 - (int)t > 0 ? 5 - (int)t : 1);
            est_texto_centro(tt, pn.x + pn.width - 24, pn.y + 12, 20, EST_CINZA);
        }
        est_end();
    }
    g_ui.esconderMao = antes;
}

/* Truco no modo offline: mostra a mão de quem vai responder (o primeiro jogador da dupla na fila). */
static void ui_preview_resposta(tp_fila *f, int dupla) {
#ifdef TRUCO_REDE
    if (rede_on) return;
#endif
    if (!f) return;
    tp_fila c = *f;
    tp_jogador j;
    while (!filaVazia(&c)) {
        removeFila(&c, &j);
        if (j.dupla == dupla) { ui_preview_jogador(&j); return; }
    }
}

/* Espera o jogador da vez agir. Devolve UI_ACAO_CARTA (índice em *carta), UI_ACAO_TRUCO ou UI_ACAO_ROUBAR. */
static int ui_turno(int podeTruco, const char *rotuloTruco, int *carta) {
    g_ui.podeTruco = podeTruco;
    snprintf(g_ui.rotuloTruco, sizeof g_ui.rotuloTruco, "%s", rotuloTruco);
    ui_drag_idx = -1;
#ifdef TRUCO_REDE
    if (rede_on) {
        int lugar = ui_lugar_vez(), meu = (lugar == rede_lugar), enviei = 0;
        for (;;) {
            char nome[60], t[220];
            tp_jogador vez;
            g_ui.cartaSolta = -1;
            g_ui.acaoPedida = 0;
            int agindo = meu && !enviei;      /* só quem está na vez mexe nas cartas */
            est_begin();
            ui_desenha_jogo(agindo ? 2 : 0);
            if (g_ui.fila && !filaVazia(g_ui.fila)) {
                topoFila(g_ui.fila, &vez);
                est_capitaliza(vez.nome, nome, sizeof nome);
                if (agindo)
                    snprintf(t, sizeof t, "Sua vez (Dupla %d).\nArraste uma carta até a mesa (ou tecle 1, 2, 3).%s", vez.dupla,
                             podeTruco ? "" : "\nSua dupla não pode pedir truco agora.");
                else if (meu)
                    snprintf(t, sizeof t, "Jogada enviada...");
                else
                    snprintf(t, sizeof t, "Vez de %s (Dupla %d).\nEsperando a jogada...", nome, vez.dupla);
                float th = est_quebra(t, 0, 0, ui_larg_prompt() - 32, 17, EST_CREME, 0);
                Rectangle p = ui_rect_prompt(th);
                est_painel(p);
                est_quebra(t, p.x + 16, p.y + 14, p.width - 32, 17, EST_CREME, 1);
            }
            est_end();
            if (agindo) {
                int tecla = -1;
                tp_jogador minha;
                if (ui_meu_jogador(&minha))
                    for (int i = 0; i < minha.cartasRestantes && i < 3; i++)
                        if (IsKeyPressed(KEY_ONE + i)) tecla = i;
                if (g_ui.cartaSolta >= 0)      { rede_manda_acao(REDE_TURNO, UI_ACAO_CARTA, g_ui.cartaSolta); enviei = 1; }
                else if (tecla >= 0)           { rede_manda_acao(REDE_TURNO, UI_ACAO_CARTA, tecla);           enviei = 1; }
                else if (g_ui.acaoPedida)      { rede_manda_acao(REDE_TURNO, g_ui.acaoPedida, -1);            enviei = 1; }
                else if (podeTruco && IsKeyPressed(KEY_T)) { rede_manda_acao(REDE_TURNO, UI_ACAO_TRUCO, -1);  enviei = 1; }
            }
            int v1, v2;
            if (ui_rede_pega(REDE_TURNO, lugar, &v1, &v2)) { *carta = v2; return v1; }
        }
    }
#endif
    /* Modo offline (todos no mesmo aparelho): no começo de cada mão, um jogador por vez: aparece o NOME
     * (2 segundos) e depois a MÃO dele (3 segundos). Só então começa a jogada. */
    if (g_ui.fila && !filaVazia(g_ui.fila)) {
        static unsigned chaveAnterior = 0;
        tp_jogador js[4];
        int nj = 0, todos3 = 1;
        unsigned chave = 7u;
        tp_fila c = *g_ui.fila;
        while (!filaVazia(&c) && nj < 4) {
            removeFila(&c, &js[nj]);
            if (js[nj].cartasRestantes != 3) todos3 = 0;
            for (int k = 0; k < js[nj].cartasRestantes && k < 3; k++)
                chave = chave * 33u + (unsigned char)js[nj].mao[k].numero * 7u + (unsigned char)js[nj].mao[k].naipe;
            nj++;
        }
        if (todos3 && nj == 4 && chave != chaveAnterior) {
            chaveAnterior = chave;
            for (int i = 0; i < 4; i++) ui_preview_jogador(&js[i]);
        }
    }
    for (;;) {
        char nome[60], t[200];
        tp_jogador vez;
        g_ui.cartaSolta = -1;
        g_ui.acaoPedida = 0;
        est_begin();
        ui_desenha_jogo(2);
        if (g_ui.fila && !filaVazia(g_ui.fila)) {
            topoFila(g_ui.fila, &vez);
            est_capitaliza(vez.nome, nome, sizeof nome);
            snprintf(t, sizeof t, "Vez de %s (Dupla %d).\nArraste uma carta até a mesa (ou tecle 1, 2, 3).%s", nome, vez.dupla,
                     podeTruco ? "" : "\nSua dupla não pode pedir truco agora.");
            float th = est_quebra(t, 0, 0, ui_larg_prompt() - 32, 17, EST_CREME, 0);
            Rectangle p = ui_rect_prompt(th);
            est_painel(p);
            est_quebra(t, p.x + 16, p.y + 14, p.width - 32, 17, EST_CREME, 1);
        }
        est_end();
        if (g_ui.cartaSolta >= 0) { *carta = g_ui.cartaSolta; return UI_ACAO_CARTA; }
        if (g_ui.acaoPedida) return g_ui.acaoPedida;
        /* atalho: 1, 2 ou 3 joga a carta sem precisar arrastar */
        if (g_ui.fila && !filaVazia(g_ui.fila)) {
            tp_jogador q;
            topoFila(g_ui.fila, &q);
            for (int i = 0; i < q.cartasRestantes && i < 3; i++)
                if (IsKeyPressed(KEY_ONE + i)) { *carta = i; return UI_ACAO_CARTA; }
        }
        if (podeTruco && IsKeyPressed(KEY_T)) return UI_ACAO_TRUCO;
    }
}

/* Alguém aceitou o truco: a mesa racha e quebra no meio (só na primeira vez de cada mão) */
static void ui_anima_quebra_mesa(void) {
    if (g_ui.mesaQuebrada || !g_ui.ativo) return;
    g_ui.animando = 1;
    g_ui.animT = 0;
    g_ui.maoTipo = rand() % 3; /* sorteia: punho desenhado ou uma das mãos de foto */
    ui_gera_lascas();
    while (g_ui.animT < UI_ANIM_DUR) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        if (dt <= 0) dt = 0.016f;
        est_begin();
        ui_desenha_jogo(0);
        est_end();
        g_ui.animT += dt;
    }
    g_ui.animando = 0;
    g_ui.mesaQuebrada = 1;
}

/* Nomes nas cadeiras: parceiros ficam de frente um para o outro */
static void ui_define_assentos(tp_fila *f) {
    tp_fila c = *f;
    tp_jogador j;
    /* No online a mesa gira para que cada jogador se veja na cadeira de baixo. Girar mantém os
     * parceiros de frente um para o outro (0 com 2, 1 com 3), então o desenho continua certo. */
    int giro = (rede_on && rede_lugar > 0) ? rede_lugar : 0;
    for (int i = 0; i < 4 && !filaVazia(&c); i++) {
        removeFila(&c, &j);
        int s = (i - giro + 4) % 4;
        snprintf(g_ui.assento[s], sizeof g_ui.assento[s], "%s", j.nome);
        g_ui.assentoDupla[s] = j.dupla;
        g_ui.assentoPers[s] = j.personagem;
    }
    g_ui.assentosOk = 1;
}

/* CÓDIGO SECRETO: na tela de cadastro, CIMA CIMA BAIXO BAIXO pula o cadastro (os jogadores ficam como
 * "jogador1".."jogador4" com personagens sorteados). Vale para os 4 jogadores e zera a cada novo jogo. */
static int ui_codigo_pos = 0; /* (a flag ui_pular_cadastro fica em plataforma.h) */

static void ui_reset_jogo(void) {
    ui_pular_cadastro = 0;
    ui_codigo_pos = 0;
    pers_para();
    memset(&g_ui, 0, sizeof g_ui);
    g_ui.cartaSolta = -1;
    ui_drag_idx = -1;
    est_jogo_escuro = 85;
}

/* ===================================================================== */
/*                  MENU DO ESC (sair para a página inicial)             */
/* ===================================================================== */


static void ui_pausa(void) {
    int confirmar = 0, primeiro = 1;
    ui_drag_idx = -1;
    for (;;) {
        int sel = -1;
        est_begin();
        ui_desenha_jogo(0);
        DrawRectangle(0, 0, EST_LARGURA, EST_ALTURA, (Color){0, 0, 0, 120});
        float ph = confirmar ? 270 : 430;
        Rectangle p = EST_RETRATO ? (Rectangle){(EST_LARGURA - 400) / 2.0f, (EST_ALTURA - ph) / 2.0f, 400, ph}
                                  : (Rectangle){440, 170, 400, ph};
        est_painel(p);
        float cx = p.x + p.width / 2;
        if (!confirmar) {
            est_texto_neg_centro("JOGO PAUSADO", cx, p.y + 20, 34, EST_AMARELO);
            if (est_botao((Rectangle){p.x + 30, p.y + 80, 340, 52}, "Continuar jogando", 22, EST_VERDE)) sel = 0;
            if (est_botao((Rectangle){p.x + 30, p.y + 144, 340, 52}, "Mutar / ativar música", 20, (Color){70, 58, 50, 255})) sel = 1;
            if (est_botao((Rectangle){p.x + 30, p.y + 208, 340, 52}, "Passar música", 20, (Color){70, 58, 50, 255})) sel = 2;
            char vol[32];
            snprintf(vol, sizeof vol, "Volume: %d%%", (int)((est_mudo ? 0.0f : est_volume) * 100 + 0.5f));
            est_texto_centro(vol, cx, p.y + 270, 16, EST_CREME);
            est_barra_volume((Rectangle){p.x + 60, p.y + 300, 280, 10});
            if (est_botao((Rectangle){p.x + 30, p.y + 330, 340, 52}, "Sair para a página inicial", 20, EST_VERMELHO)) sel = 3;
            est_texto_centro("ESC volta ao jogo", cx, p.y + 394, 15, EST_CINZA);
        } else {
            est_texto_neg_centro("Sair da partida?", cx, p.y + 20, 32, EST_AMARELO);
            est_quebra("A partida em andamento será perdida e vocês voltam para a página inicial.", p.x + 30, p.y + 76, 340, 19, EST_CREME, 1);
            if (est_botao((Rectangle){p.x + 30, p.y + 160, 160, 56}, "Sim, sair", 20, EST_VERMELHO)) sel = 10;
            if (est_botao((Rectangle){p.x + 210, p.y + 160, 160, 56}, "Voltar", 20, EST_VERDE)) sel = 11;
        }
        if (!primeiro && IsKeyPressed(KEY_ESCAPE)) sel = confirmar ? 11 : 0;
        primeiro = 0;
        est_end();
        if (sel == 0) return;
        if (sel == 1) est_mutar_musica();
        if (sel == 2) est_passar_musica();
        if (sel == 3) confirmar = 1;
        if (sel == 11) confirmar = 0;
        if (sel == 10) {
            if (ui_voltar_armado) UI_LONGJMP(ui_voltar_menu);
            return;
        }
    }
}

/* ESC fora da partida: volta para a página inicial.
 *  - armado == 2: cadastro dos jogadores (nome/personagem) -> cancela e volta ao menu (longjmp);
 *  - telas abertas pelo menu (O que é Truco, Mural, Caderneta): ligam o aviso ui_esc_pedido e a tela fecha. */
static int ui_esc_pedido = 0;

static int ui_esc_sair(void) { /* a tela chama isto a cada frame: 1 se o ESC foi apertado */
    int r = ui_esc_pedido;
    ui_esc_pedido = 0;
    return r;
}

static void ui_esc_jogo(void) {
    if (ui_voltar_armado == 1 && g_ui.ativo) ui_pausa();
    else if (ui_voltar_armado == 2) UI_LONGJMP(ui_voltar_menu);
    else if (!ui_voltar_armado) ui_esc_pedido = 1;
}

/* ===================================================================== */
/*                         CAIXA DE TEXTO                                */
/* ===================================================================== */
static int ui_utf8(int cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
    return 0;
}

/* Processa as teclas digitadas neste frame. Chamar 1 vez por frame. */
static void ui_edita_texto(char *buf, int max, int minusculo) {
    static double seguro = 0, ultimo = 0;
    int cp;
    while ((cp = GetCharPressed()) > 0) {
        if (!((cp >= 32 && cp <= 126) || (cp >= 160 && cp <= 255))) continue;
        if (minusculo && cp >= 'A' && cp <= 'Z') cp = cp - 'A' + 'a';
        char u[4];
        int k = ui_utf8(cp, u);
        int n = (int)strlen(buf);
        if (k > 0 && n + k < max) { memcpy(buf + n, u, k); buf[n + k] = 0; }
    }
    int apagar = 0;
    double t = GetTime();
    if (IsKeyPressed(KEY_BACKSPACE)) { apagar = 1; seguro = t; ultimo = t; }
    else if (IsKeyDown(KEY_BACKSPACE) && t - seguro > 0.4 && t - ultimo > 0.04) { apagar = 1; ultimo = t; }
    if (apagar) {
        int n = (int)strlen(buf);
        if (n > 0) {
            n--;
            while (n > 0 && (((unsigned char)buf[n]) & 0xC0) == 0x80) n--;
            buf[n] = 0;
        }
    }
}

/* TECLADO NA TELA (celular). Desenha as teclas dentro de "area" e edita buf.
 * Retorna 1 quando o jogador toca em "OK". A primeira letra de cada palavra sai maiúscula. */
static int ui_teclado_virtual(char *buf, int max, Rectangle area) {
    static const char *linhas[] = {"1234567890", "qwertyuiop", "asdfghjkl\xc3\xa7", "zxcvbnm", "\xc3\xa1\xc3\xa9\xc3\xad\xc3\xb3\xc3\xba\xc3\xa3\xc3\xb5\xc3\xa2\xc3\xaa\xc3\xb4"};
    const int nl = 5;
    float gap = 8, kh = (area.height - gap * nl) / (nl + 1), kw = (area.width - gap * 9) / 10;
    int n = (int)strlen(buf);
    int maius = (n == 0 || buf[n - 1] == ' ');
    int ok = 0;
    for (int l = 0; l < nl; l++) {
        int tam = 0; /* quantidade de teclas (UTF-8) da linha */
        for (const char *c = linhas[l]; *c; c++) if ((((unsigned char)*c) & 0xC0) != 0x80) tam++;
        float x0 = area.x + (area.width - (tam * kw + (tam - 1) * gap)) / 2;
        const char *c = linhas[l];
        for (int i = 0; i < tam; i++) {
            char tecla[3] = {0, 0, 0};
            int len = ((((unsigned char)*c) & 0xE0) == 0xC0) ? 2 : 1;
            memcpy(tecla, c, len);
            c += len;
            char rot[3];
            memcpy(rot, tecla, 3);
            if (maius && len == 1 && rot[0] >= 'a' && rot[0] <= 'z') rot[0] = (char)(rot[0] - 'a' + 'A');
            if (maius && len == 2 && (unsigned char)rot[0] == 0xC3 && (unsigned char)rot[1] >= 0xA0 && (unsigned char)rot[1] <= 0xBE)
                rot[1] = (char)((unsigned char)rot[1] - 0x20); /* á -> Á ... */
            Rectangle r = {x0 + i * (kw + gap), area.y + l * (kh + gap), kw, kh};
            if (est_botao(r, rot, 26, (Color){70, 58, 50, 255}) && n + len < max) {
                memcpy(buf + n, rot, len);
                buf[n + len] = 0;
                n += len;
            }
        }
    }
    float y = area.y + nl * (kh + gap);
    if (est_botao((Rectangle){area.x, y, kw * 3 + gap * 2, kh}, "Apagar", 22, EST_VERMELHO) && n > 0) {
        n--;
        while (n > 0 && (((unsigned char)buf[n]) & 0xC0) == 0x80) n--;
        buf[n] = 0;
    }
    if (est_botao((Rectangle){area.x + kw * 3 + gap * 3, y, kw * 4 + gap * 3, kh}, "Espaço", 22, (Color){70, 58, 50, 255}) && n > 0 && buf[n - 1] != ' ' && n + 1 < max) {
        buf[n] = ' ';
        buf[n + 1] = 0;
    }
    int vazio = 1;
    for (const char *q = buf; *q; q++) if (*q != ' ') vazio = 0;
    if (est_botao_ex((Rectangle){area.x + kw * 7 + gap * 7, y, kw * 3 + gap * 2, kh}, "OK", 24, EST_VERDE, !vazio)) ok = 1;
    return ok;
}

/* Pergunta um texto (ex.: nome do jogador). Retorna só quando houver algo digitado. */
static void ui_texto(const char *titulo, const char *dica, char *buf, int max) {
    buf[0] = 0;
    for (;;) {
        int ok = 0;
        Rectangle p = {(EST_LARGURA - 560) / 2.0f, EST_RETRATO ? (EST_ALTURA - 300) / 2.0f : 190, 560, 300};
        est_begin();
        ui_desenha_jogo(0);
        est_painel(p);
        est_texto_neg_centro(titulo, p.x + p.width / 2, p.y + 22, 30, EST_AMARELO);
        est_quebra(dica, p.x + 40, p.y + 70, p.width - 80, 18, EST_CINZA, 1);
        Rectangle caixa = {p.x + 40, p.y + 130, p.width - 80, 54};
        DrawRectangleRounded(caixa, 0.2f, 8, (Color){250, 245, 232, 255});
        char tmp[200];
        snprintf(tmp, sizeof tmp, "%s%s", buf, (((int)(GetTime() * 2)) % 2 == 0) ? "|" : "");
        est_texto_neg(tmp, caixa.x + 14, caixa.y + 11, 28, (Color){25, 25, 30, 255});
        ui_edita_texto(buf, max, 0);
        int vazio = 1;
        for (const char *c = buf; *c; c++) if (*c != ' ') vazio = 0;
        if (est_botao_ex((Rectangle){p.x + 40, p.y + 210, p.width - 80, 54}, "Confirmar", 22, EST_VERDE, !vazio)) ok = 1;
        if (!vazio && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) ok = 1;
        est_end();
        if (ok) {
            /* tira espaços das pontas */
            int ini = 0, fim = (int)strlen(buf);
            while (buf[ini] == ' ') ini++;
            while (fim > ini && buf[fim - 1] == ' ') fim--;
            memmove(buf, buf + ini, fim - ini);
            buf[fim - ini] = 0;
            return;
        }
    }
}

/* Pergunta o nome do jogador E o personagem dele (ícones embaixo da caixa de texto).
 * Clicar num ícone escolhe o personagem e ele fala a frase de efeito. ocupados[i] != 0: personagem já usado.
 * *personagem: entra com a escolha atual (ou -1) e sai com a escolha final. */
static void ui_nome_personagem(const char *titulo, const char *dica, char *buf, int max, int *personagem, const char *ocupados) {
    buf[0] = 0;
    if (*personagem >= 0 && *personagem < PERS_N && ocupados[*personagem]) *personagem = -1;
#ifdef TRUCO_TOQUE
    int editando = 1; /* começa digitando o nome no teclado da tela */
#endif
    for (;;) {
        { /* código secreto CIMA CIMA BAIXO BAIXO: pula o cadastro */
            static const int seq[4] = {KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN};
            int tecla = IsKeyPressed(KEY_UP) ? KEY_UP : (IsKeyPressed(KEY_DOWN) ? KEY_DOWN : 0);
            if (tecla) {
                if (tecla == seq[ui_codigo_pos]) ui_codigo_pos++;
                else ui_codigo_pos = (tecla == KEY_UP) ? 1 : 0;
                if (ui_codigo_pos >= 4) { ui_codigo_pos = 0; ui_pular_cadastro = 1; buf[0] = 0; return; }
            }
        }
        int ok = 0;
        Rectangle p = EST_RETRATO ? (Rectangle){14, 90, EST_LARGURA - 28, 900} : (Rectangle){190, 30, 900, 660};
        est_begin();
        ui_desenha_jogo(0);
        est_painel(p);
        est_texto_neg_centro(titulo, p.x + p.width / 2, p.y + 14, 30, EST_AMARELO);
        est_quebra(dica, p.x + 40, p.y + 58, p.width - 80, 18, EST_CINZA, 1);
        Rectangle caixa = {p.x + 40, p.y + 112, p.width - 80, 54};
        DrawRectangleRounded(caixa, 0.2f, 8, (Color){250, 245, 232, 255});
        char tmp[200];
        snprintf(tmp, sizeof tmp, "%s%s", buf, (((int)(GetTime() * 2)) % 2 == 0) ? "|" : "");
        est_texto_neg(tmp, caixa.x + 14, caixa.y + 11, 28, (Color){25, 25, 30, 255});
        ui_edita_texto(buf, max, 0);
#ifdef TRUCO_TOQUE
        /* celular: tocar na caixa abre o teclado na tela; "OK" fecha o teclado e mostra os personagens */
        if (!editando && CheckCollisionPointRec(GetMousePosition(), caixa) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editando = 1;
        if (editando) {
            float kbh = p.height - 204;
            if (kbh > 520) kbh = 520; /* em pé: teclas não ficam gigantes */
            float kbm = EST_RETRATO ? 14.0f : 40.0f;
            if (ui_teclado_virtual(buf, max, (Rectangle){p.x + kbm, p.y + 184, p.width - 2 * kbm, kbh})) editando = 0;
            est_end();
            continue;
        }
#endif
        est_texto_neg_centro("Escolha o seu personagem", p.x + p.width / 2, p.y + (EST_RETRATO ? 196 : 172), 22, EST_CREME);
        /* Grade dos ícones: as linhas se dividem por igual e o tamanho do ícone encolhe sozinho
         * se entrarem mais personagens (cada linha fica centralizada no painel). */
        const int maxcol = EST_RETRATO ? 4 : 6;
        int filas = (PERS_N + maxcol - 1) / maxcol;
        int nfila[16], ini[16];
        for (int f = 0, visto = 0; f < filas; f++) {
            nfila[f] = PERS_N / filas + (f < PERS_N % filas ? 1 : 0);
            ini[f] = visto;
            visto += nfila[f];
        }
        float gap = 18, y0 = p.y + (EST_RETRATO ? 246 : 214);
        float livre = (p.y + p.height - 130) - y0;              /* até o nome e o botão Confirmar */
        float is = EST_RETRATO ? 140.0f : 104.0f;
        float cabeL = (p.width - 24 - (nfila[0] - 1) * gap) / nfila[0];
        float cabeA = (livre - filas * 52) / filas;   /* 52 = espaço do nome embaixo de cada ícone */
        if (is > cabeL) is = cabeL;
        if (is > cabeA) is = cabeA;
        if (is < 48) is = 48;
        Vector2 m = GetMousePosition();
        for (int i = 0; i < PERS_N; i++) {
            int fila = 0;
            while (fila + 1 < filas && i >= ini[fila + 1]) fila++;
            int nl = nfila[fila], col = i - ini[fila];          /* quantos na linha e a coluna */
            float x0 = p.x + (p.width - (nl * is + (nl - 1) * gap)) / 2;
            Rectangle r = {x0 + col * (is + gap), y0 + fila * (is + 52), is, is};
            int sel = (*personagem == i), uso = ocupados[i] != 0;
            int sobre = !uso && CheckCollisionPointRec(m, r);
            if (sobre) { est_hover = 1; if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { *personagem = i; pers_fala(i, PERS_FRASE, NULL); } }
            if (sel) DrawRectangleRounded((Rectangle){r.x - 6, r.y - 6, r.width + 12, r.height + 12}, 0.12f, 8, EST_AMARELO);
            else if (sobre) DrawRectangleRounded((Rectangle){r.x - 4, r.y - 4, r.width + 8, r.height + 8}, 0.12f, 8, (Color){255, 255, 255, 150});
            if (pers[i].icone_ok)
                DrawTexturePro(pers[i].icone, (Rectangle){0, 0, (float)pers[i].icone.width, (float)pers[i].icone.height}, r, (Vector2){0, 0}, 0.0f, WHITE);
            else
                DrawRectangleRounded(r, 0.1f, 8, (Color){70, 60, 55, 255});
            if (uso) {
                DrawRectangleRounded(r, 0.1f, 8, (Color){0, 0, 0, 170});
                est_texto_neg_centro("EM USO", r.x + is / 2, r.y + is / 2 - 9, 18, EST_CREME);
            }
            est_texto_neg_centro(pers[i].curto, r.x + is / 2, r.y + is + 10, 16, sel ? EST_AMARELO : EST_CREME);
            if (sel && pers_falando_agora() == i) { /* o personagem está falando: balão */
                int pts = ((int)(GetTime() * 4)) % 3 + 1;
                char rot[8];
                snprintf(rot, sizeof rot, "%.*s", pts, "...");
                ui_balao(r.x + is / 2, r.y - 8, rot);
            }
        }
        if (*personagem >= 0)
            est_texto_neg_centro(pers[*personagem].nome, p.x + p.width / 2, p.y + p.height - 118, 24, EST_AMARELO);
        else
            est_texto_centro("Clique em um personagem para escolher.", p.x + p.width / 2, p.y + p.height - 114, 20, EST_CINZA);
        int vazio = 1;
        for (const char *c = buf; *c; c++) if (*c != ' ') vazio = 0;
        int pronto = !vazio && *personagem >= 0;
        if (est_botao_ex((Rectangle){p.x + 40, p.y + p.height - 66, p.width - 80, 50}, "Confirmar", 22, EST_VERDE, pronto)) ok = 1;
        if (pronto && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) ok = 1;
        est_end();
        if (ok) {
            int ini = 0, fim = (int)strlen(buf);
            while (buf[ini] == ' ') ini++;
            while (fim > ini && buf[fim - 1] == ' ') fim--;
            memmove(buf, buf + ini, fim - ini);
            buf[fim - ini] = 0;
            return;
        }
    }
}

/* ===================================================================== */
/*               "ROUBAR" = TESTE DE REFLEXO (skill check)               */
/* ===================================================================== */
/* Uma agulha gira em volta do disco (a imagem skillcheck.png). Aperte ESPAÇO (ou clique) quando
 * ela estiver dentro da zona amarela. A velocidade sorteia entre moderada e rápida a cada teste.
 * Retorna 1 se acertou, 0 se errou. */
static void ui_arco(float cx, float cy, float r0, float r1, float a0, float a1, Color c) {
    for (float a = a0; a < a1; a += 3.0f) {
        float b = a + 3.0f > a1 ? a1 : a + 3.0f;
        float s0 = sinf(a * 0.0174533f), c0 = cosf(a * 0.0174533f), s1 = sinf(b * 0.0174533f), c1 = cosf(b * 0.0174533f);
        Vector2 p1 = {cx + r0 * s0, cy - r0 * c0}, p2 = {cx + r1 * s0, cy - r1 * c0};
        Vector2 p3 = {cx + r1 * s1, cy - r1 * c1}, p4 = {cx + r0 * s1, cy - r0 * c1};
        est_tri(p1, p2, p3, c);
        est_tri(p1, p3, p4, c);
    }
}

static int ui_skill_check_local(void) {
    int rapido = rand() % 2;
    float vel = rapido ? 500.0f + (float)(rand() % 100) : 380.0f + (float)(rand() % 60); /* graus por segundo */
    float larg = rapido ? 26.0f : 30.0f;                                /* zona amarela mais estreita = mais difícil */
    float ini = (float)(rand() % 360);                                  /* onde começa a zona amarela */
    float a0 = ini - vel * (0.55f + 0.45f * ((float)rand() / RAND_MAX));  /* a agulha começa antes da zona (pouco tempo para reagir) */
    const float espera = 0.8f;                                          /* tempo parada antes de começar a girar */
    double t0 = GetTime();
    int resultado = -1;
    double tfim = 0;
    float ang = a0;
    for (;;) {
        double t = GetTime() - t0;
        int apertou = IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (resultado < 0) {
            float antes = ang; /* posição que o jogador estava VENDO (frame anterior) */
            ang = a0 + vel * (t > espera ? (float)(t - espera) : 0.0f);
            if (t > espera) {
                /* vale o que o jogador estava VENDO na hora do toque (a posição do frame anterior), com uma folga
                 * mínima de 2 graus (a espessura da agulha). A agulha para onde o jogador a viu. */
                const float tol = 2.0f;
                if (apertou) {
                    /* a agulha dá voltas sem parar: só termina quando a pessoa aperta (acertou ou errou).
                     * A distância até o começo da zona é medida dentro da volta (0 a 360 graus). */
                    float d = fmodf(antes - ini, 360.0f);
                    if (d < 0) d += 360.0f;
                    ang = antes;
                    resultado = (d <= larg + tol || d >= 360.0f - tol) ? 1 : 0;
                    tfim = t;
                }
            }
        }
        Rectangle p = EST_RETRATO ? (Rectangle){(EST_LARGURA - 500) / 2.0f, (EST_ALTURA - 570) / 2.0f, 500, 570}
                                  : (Rectangle){390, 76, 500, 570};
        float cx = p.x + p.width / 2, cy = p.y + 312, H = 165; /* centro e meio-lado do disco */
        est_begin();
        ui_desenha_jogo(0);
        est_painel(p);
        est_texto_neg_centro("ROUBAR", cx, p.y + 12, 32, EST_AMARELO);
        est_quebra("Alguém está de olho em você! A agulha gira até você apertar: ESPAÇO (ou clique) quando ela passar pela zona amarela.",
                   p.x + 30, p.y + 56, p.width - 60, 17, EST_CREME, 1);
        if (est_tex_skill_ok)
            DrawTexturePro(est_tex_skill, (Rectangle){0, 0, (float)est_tex_skill.width, (float)est_tex_skill.height},
                           (Rectangle){cx - H, cy - H, 2 * H, 2 * H}, (Vector2){0, 0}, 0.0f, WHITE);
        else {
            DrawCircle((int)cx, (int)cy, H, WHITE);
            DrawCircle((int)cx, (int)cy, H * 0.93f, BLACK);
            DrawCircle((int)cx, (int)cy, H * 0.53f, WHITE);
        }
        float ox = cx - 0.006f * H, oy = cy - 0.002f * H; /* o centro do desenho não é exatamente o centro da imagem */
        float r0 = 0.56f * H, r1 = 0.85f * H;
        ui_arco(ox, oy, r0, r1, ini, ini + larg, (Color){242, 194, 48, 255});
        float na = ang * 0.0174533f, ns = sinf(na), nc = cosf(na);
        Color cor = resultado == 1 ? EST_VERDE : (resultado == 0 ? EST_VERMELHO : (Color){235, 55, 45, 255});
        DrawLineEx((Vector2){ox + (r0 - 6) * ns, oy - (r0 - 6) * nc}, (Vector2){ox + (r1 + 6) * ns, oy - (r1 + 6) * nc}, 6, cor);
        DrawCircle((int)(ox + (r1 + 6) * ns), (int)(oy - (r1 + 6) * nc), 6, cor);
        if (resultado == 1)      est_texto_neg_centro("ACERTOU!", cx, p.y + p.height - 62, 40, EST_VERDE);
        else if (resultado == 0) est_texto_neg_centro("ERROU!", cx, p.y + p.height - 62, 40, EST_VERMELHO);
        else                     est_texto_neg_centro(t < espera ? "Prepare-se..." : "AGORA!", cx, p.y + p.height - 56, 32, t < espera ? EST_CINZA : EST_CREME);
        est_end();
        if (resultado >= 0 && t - tfim > 0.9) return resultado;
    }
}

/* No online só quem está roubando joga o teste de reflexo; os outros três esperam e recebem
 * o resultado pela rede (confiança entre amigos: é o aparelho dele que diz se acertou). */
static int ui_skill_check(void) {
#ifdef TRUCO_REDE
    if (rede_on) {
        int lugar = ui_lugar_vez(), meu = (lugar == rede_lugar), enviei = 0;
        if (meu) { rede_manda_acao(REDE_SORTE, ui_skill_check_local() ? 1 : 0, 0); enviei = 1; }
        (void)enviei;
        for (;;) {
            char t[200];
            snprintf(t, sizeof t, meu ? "Resultado enviado..." : "%s está tentando a sorte...", ui_nome_lugar(lugar));
            float th = est_quebra(t, 0, 0, ui_larg_prompt() - 32, 19, EST_CREME, 0);
            Rectangle p = ui_rect_prompt(th);
            est_begin();
            ui_desenha_jogo(0);
            est_painel(p);
            est_quebra(t, p.x + 16, p.y + 14, p.width - 32, 19, EST_CREME, 1);
            est_end();
            int v1, v2;
            if (ui_rede_pega(REDE_SORTE, lugar, &v1, &v2)) return v1 ? 1 : 0;
        }
    }
#endif
    return ui_skill_check_local();
}

/* ===================================================================== */
/*                     TELA INICIAL E "O QUE É TRUCO?"                   */
/* ===================================================================== */
#define UI_MENU_JOGAR 1
#define UI_MENU_COMO 2
#define UI_MENU_MURAL 3
#define UI_MENU_CADERNETA 4
#define UI_MENU_CREDITOS 5
#define UI_MENU_SAIR 6
#define UI_MENU_ONLINE 7

/* Tela inicial: fundo = foto do Bar do Pato. O único jeito de fechar o jogo é o botão "Sair do jogo"
 * (o ESC foi desativado em main.c) - ou o X da janela. */
static int ui_menu_principal(void) {
    int sel = 0;
    est_usar_fundo(EST_FUNDO_INICIO);
    while (!sel) {
        ui_esc_pedido = 0; /* na página inicial o ESC não faz nada */
        est_begin();
        Rectangle p = EST_RETRATO ? (Rectangle){(EST_LARGURA - 420) / 2.0f, (EST_ALTURA - 614) / 2.0f, 420, 614}
                                  : (Rectangle){60, 70, 420, 614};
        est_painel(p);
        float cx = p.x + p.width / 2;
        est_texto_neg_centro("TRUCO", cx, p.y + 22, 88, EST_AMARELO);
        est_texto_centro("Bar do Pato", cx, p.y + 122, 30, EST_CREME);
        /* "Jogar online" só existe na versão do navegador: é lá que o jogo fala com o servidor. */
        const char *rot[7];
        int id[7], nb = 0;
        rot[nb] = "Iniciar jogo";   id[nb++] = UI_MENU_JOGAR;
#ifdef TRUCO_REDE
        rot[nb] = "Jogar online";   id[nb++] = UI_MENU_ONLINE;
#endif
        rot[nb] = "O que é Truco?"; id[nb++] = UI_MENU_COMO;
        rot[nb] = "Mural";          id[nb++] = UI_MENU_MURAL;
        rot[nb] = "Caderneta";      id[nb++] = UI_MENU_CADERNETA;
        rot[nb] = "Créditos";       id[nb++] = UI_MENU_CREDITOS;
        rot[nb] = "Sair do jogo";   id[nb++] = UI_MENU_SAIR;
        float passo = 416.0f / nb, bh = passo - 12;
        if (bh > 52) bh = 52;
        if (bh < 42) bh = 42;
        for (int i = 0; i < nb; i++) {
            Color c = (Color){70, 58, 50, 255};
            if (id[i] == UI_MENU_JOGAR)  c = EST_VERDE;
            if (id[i] == UI_MENU_ONLINE) c = (Color){45, 95, 130, 255};
            if (id[i] == UI_MENU_SAIR)   c = EST_VERMELHO;
            if (est_botao((Rectangle){p.x + 40, p.y + 170 + i * passo, p.width - 80, bh}, rot[i], 24, c)) sel = id[i];
        }
        est_texto_centro("Música: botões no canto superior direito", cx, p.y + p.height - 26, 14, EST_CINZA);
        est_end();
    }
    return sel;
}

/* A "aba" que explica o que é o truco (3 abas: o jogo, as regras e os recursos do bar) */
static void ui_como_jogar(void) {
    static const char *abas[3] = {"O que é Truco?", "Como se joga", "Recursos do Bar"};
    static const char *textos[3] = {
        "O Truco é um jogo de cartas brasileiro, clássico das mesas de bar e das rodas de amigos. Aqui ele é jogado em duplas: "
        "são quatro jogadores, a Dupla 1 (jogadores 1 e 3) contra a Dupla 2 (jogadores 2 e 4), cada um sentado de frente para o parceiro. "
        "Vence a partida a primeira dupla que chegar a 12 pontos.\n\n"
        "O baralho tem 40 cartas (sem 8, 9 e 10) e cada jogador recebe 3 cartas por mão.\n\n"
        "Força das cartas, da mais fraca para a mais forte:\n"
        "4  <  5  <  6  <  7  <  Q  <  J  <  K  <  A  <  2  <  3\n\n"
        "MANILHAS: a carta virada na mesa (a \"vira\") define a manilha, que é a carta seguinte na ordem acima. "
        "Exemplo: se a vira for um 7, as Damas (Q) são as manilhas. As manilhas vencem qualquer outra carta e, "
        "entre elas, quem decide é o naipe: Ouros < Espadas < Copas < Paus.",

        "Cada mão tem até 3 rodadas. Em cada rodada os 4 jogadores jogam uma carta e a dupla da carta mais forte leva a rodada. "
        "Quem vencer 2 rodadas leva a mão.\n\n"
        "CANGOU (empate): se uma rodada empatar, quem ganhar a rodada seguinte leva a mão. Se todas empatarem, a mão fica com a dupla de quem começou.\n\n"
        "VALOR DA MÃO: a mão começa valendo 1 ponto. Na sua vez, você pode pedir TRUCO e a mão passa a valer 3. A dupla rival pode:\n"
        "- Aceitar: a mão passa a valer o novo valor;\n"
        "- Correr: a dupla que pediu leva a mão com o valor de antes;\n"
        "- Aumentar: pedir SEIS (6) e, depois, DOZE (12).\n"
        "A mesma dupla não pode pedir duas vezes seguidas.\n\n"
        "Quem chegar a 12 pontos vence a partida!",

        "ROUBAR: na sua vez você pode tentar trocar uma carta da mão por outra do baralho. Escolha a carta e aperte ESPAÇO (ou clique) "
        "quando a agulha giratória passar pela zona amarela do disco (a velocidade varia entre moderada e rápida). Se errar, ou se perceberem o baralho sumindo (só dá para trocar 2 cartas por mão), "
        "sua dupla é pega roubando e perde a mão!\n\n"
        "VAR: no fim da partida você revê todas as rodadas, uma por uma: quem jogou o quê, quem pediu truco e quem correu.\n\n"
        "MURAL: o ranking de mãos ganhas e o Mural da Vergonha, com a taxa de quem mais corre do truco.\n\n"
        "CADERNETA: cada jogador fica registrado pelo nome, com partidas jogadas, mãos ganhas, trucos pedidos e corridas.\n\n"
        "MÚSICA: o bar nunca fica em silêncio. As músicas tocam em ordem aleatória; use os botões no canto superior direito "
        "para mutar ou pular para a próxima."};
    int aba = 0, sair = 0;
    est_usar_fundo(EST_FUNDO_INICIO);
    while (!sair) {
        est_begin();
        Rectangle p = ui_painel_grande();
        est_painel(p);
        float tw = EST_RETRATO ? (p.width - 48) / 3.0f - 10 : 256, tstep = tw + (EST_RETRATO ? 10 : 14);
        for (int i = 0; i < 3; i++)
            if (est_botao((Rectangle){p.x + 24 + i * tstep, p.y + 16, tw, 46}, abas[i], EST_RETRATO ? 16 : 19, i == aba ? EST_VERDE : (Color){70, 58, 50, 255}))
                aba = i;
        DrawRectangle((int)p.x + 24, (int)p.y + 72, (int)p.width - 48, 2, (Color){255, 255, 255, 50});
        est_quebra(textos[aba], p.x + 36, p.y + 90, p.width - 72, 20, EST_CREME, 1);
        if (est_botao((Rectangle){p.x + p.width - 250, p.y + p.height - 66, 220, 48}, "Voltar", 20, (Color){70, 58, 50, 255})) sair = 1;
        if (IsKeyPressed(KEY_LEFT) && aba > 0) aba--;
        if (IsKeyPressed(KEY_RIGHT) && aba < 2) aba++;
        est_end();
        if (ui_esc_sair()) sair = 1; /* ESC volta para a página inicial */
    }
}

/* ===================================================================== */
/*                                  VAR                                  */
/* ===================================================================== */
/* Passa as rodadas da partida uma a uma (lista duplamente encadeada: anterior / próxima) */
static void ui_var(tp_listad *lista, const char *rotuloSair) {
    if (!lista || listad_vazia(lista)) {
        ui_aviso("O histórico do VAR está vazio!");
        return;
    }
    tp_no *atual = lista->inicio;
    int sair = 0;
    while (!sair) {
        tp_salvar *in = &atual->info;
        int total = 0, idx = 0;
        for (tp_no *q = lista->inicio; q; q = q->prox) { total++; if (q == atual) idx = total; }
        int todasJogaram = 1;
        for (int i = 0; i < 4; i++) if (in->cartas[i].cartaJogada.numero == 0) todasJogaram = 0;

        est_begin();
        Rectangle p = ui_painel_tela(700);
        est_painel(p);
        char tmp[300];
        snprintf(tmp, sizeof tmp, "VAR  -  Mão %d  |  Rodada %d", in->mao, in->numRodada);
        est_texto_neg(tmp, p.x + 36, p.y + 20, 36, EST_AMARELO);
        snprintf(tmp, sizeof tmp, "%d / %d", idx, total);
        est_texto_neg_centro(tmp, p.x + p.width - 70, p.y + 26, 28, EST_CREME);

        float cw = 120, ch = 168, gap = 50;
        float x0 = p.x + (p.width - (4 * cw + 3 * gap)) / 2;
        for (int i = 0; i < 4; i++) {
            Rectangle r = {x0 + i * (cw + gap), p.y + 90, cw, ch};
            carta_jogada *cj = &in->cartas[i];
            if (cj->cartaJogada.numero != 0) {
                int fl = (todasJogaram && !in->corre && in->vencedor != 0 && cj->dupla == in->vencedor) ? EST_CARTA_DESTAQUE : 0;
                est_carta(r, cj->cartaJogada, fl);
                char nome[60];
                est_capitaliza(cj->jogador, nome, sizeof nome);
                BeginScissorMode((int)r.x - 20, (int)(r.y + ch + 10), (int)cw + 40, 50);
                est_texto_neg_centro(nome, r.x + cw / 2, r.y + ch + 12, 18, est_cor_dupla(cj->dupla));
                snprintf(tmp, sizeof tmp, "Dupla %d", cj->dupla);
                est_texto_centro(tmp, r.x + cw / 2, r.y + ch + 34, 14, EST_CINZA);
                EndScissorMode();
            } else {
                est_carta(r, (carta){0, ' '}, EST_CARTA_VAZIA);
                est_texto_centro("Não jogou", r.x + cw / 2, r.y + ch + 12, 16, EST_CINZA);
            }
        }

        float y = p.y + 330;
        DrawRectangle((int)p.x + 24, (int)y - 10, (int)p.width - 48, 2, (Color){255, 255, 255, 50});
        if (strlen(in->quemTrucou.nome) > 0) {
            char nome[60];
            est_capitaliza(in->quemTrucou.nome, nome, sizeof nome);
            snprintf(tmp, sizeof tmp, "Último pedido (Truco/Seis/Doze) feito por: %s", nome);
            est_texto(tmp, p.x + 40, y, 22, EST_CREME);
            if (in->corre == 1) snprintf(tmp, sizeof tmp, "A dupla %d recusou o pedido (correu).", in->quemRetrucou);
            else                snprintf(tmp, sizeof tmp, "A dupla %d aceitou o pedido.", in->quemRetrucou);
            est_texto(tmp, p.x + 40, y + 32, 22, EST_CREME);
        } else {
            est_texto("Ninguém pediu truco nesta rodada.", p.x + 40, y, 22, EST_CREME);
        }
        if (in->corre == 1)                        snprintf(tmp, sizeof tmp, "Resultado: correram do truco! Vitória da Dupla %d!", in->vencedor);
        else if (in->vencedor == 0)                snprintf(tmp, sizeof tmp, "Resultado: rodada empatada (cangou)!");
        else if (!todasJogaram)                    snprintf(tmp, sizeof tmp, "Resultado: pegos roubando! A Dupla %d leva a mão!", in->vencedor);
        else                                       snprintf(tmp, sizeof tmp, "Resultado: vitória da Dupla %d!", in->vencedor);
        est_texto_neg(tmp, p.x + 40, y + 84, 28, EST_AMARELO);

        int rt = EST_RETRATO;
        float by = p.y + p.height - (rt ? 132 : 70);
        float bw = rt ? (p.width - 56) / 2 : 220;
        if (est_botao_ex((Rectangle){p.x + 36, by, bw, 50}, "< Anterior", 20, (Color){70, 58, 50, 255}, atual->ant != NULL) ||
            (IsKeyPressed(KEY_LEFT) && atual->ant != NULL))
            atual = atual->ant;
        else if (est_botao_ex((Rectangle){p.x + 36 + bw + 16, by, bw, 50}, "Próxima >", 20, (Color){70, 58, 50, 255}, atual->prox != NULL) ||
                 (IsKeyPressed(KEY_RIGHT) && atual->prox != NULL))
            atual = atual->prox;
        Rectangle bSair = rt ? (Rectangle){p.x + 36, by + 62, p.width - 72, 50} : (Rectangle){p.x + p.width - 276, by, 240, 50};
        if (est_botao(bSair, rotuloSair, 20, EST_VERDE)) sair = 1;
        est_end();
    }
}

/* ===================================================================== */
/*                                 MURAL                                 */
/* ===================================================================== */
#define UI_MURAL_VIS 8 /* linhas visíveis em cada lista do mural (o resto se vê rolando o mouse) */

static int ui_cmp_vergonha(const void *a, const void *b) {
    const tp_fregues *x = (const tp_fregues *)a, *y = (const tp_fregues *)b;
    float tx = x->trucos > 0 ? (float)x->vezesCorridas / x->trucos : 0.0f;
    float ty = y->trucos > 0 ? (float)y->vezesCorridas / y->trucos : 0.0f;
    if (tx < ty) return 1;
    if (tx > ty) return -1;
    return y->vezesCorridas - x->vezesCorridas;
}

/* modo 0 = ranking de mãos ganhas; modo 1 = mural da vergonha (taxa de corridas) */
static void ui_mural_lista(Rectangle r, const char *titulo, Color corTitulo, tp_fregues *v, int n, int off, int modo, const char *sel, int *clicado) {
    est_painel_cor(r, (Color){0, 0, 0, 110}, (Color){255, 255, 255, 70});
    est_texto_neg_centro(titulo, r.x + r.width / 2, r.y + 10, 22, corTitulo);
    float hy = r.y + 46;
    est_texto("#", r.x + 16, hy, 14, EST_CINZA);
    est_texto("Jogador", r.x + 56, hy, 14, EST_CINZA);
    if (modo == 0) {
        est_texto_direita("Mãos", r.x + 380, hy, 14, EST_CINZA);
        est_texto_direita("Trucos", r.x + 460, hy, 14, EST_CINZA);
        est_texto_direita("Correu", r.x + 540, hy, 14, EST_CINZA);
    } else {
        est_texto_direita("Recebidos", r.x + 378, hy, 14, EST_CINZA);
        est_texto_direita("Corridas", r.x + 450, hy, 14, EST_CINZA);
        est_texto_direita("Taxa", r.x + 552, hy, 14, EST_CINZA);
    }
    if (n == 0) {
        est_texto_centro("Nenhum freguês registrado ainda.", r.x + r.width / 2, r.y + 110, 18, EST_CINZA);
        return;
    }
    float rh = 29, y0 = r.y + 72;
    int vis = UI_MURAL_VIS;
    for (int k = 0; k < vis && off + k < n; k++) {
        int i = off + k;
        float y = y0 + k * rh;
        Rectangle linha = {r.x + 6, y, r.width - 12, rh};
        if (k % 2 == 0) DrawRectangle((int)linha.x, (int)y, (int)linha.width, (int)rh, (Color){255, 255, 255, 18});
        if (sel && sel[0] && strcmp(sel, v[i].nome) == 0) { /* jogador selecionado para remover */
            DrawRectangle((int)linha.x, (int)y, (int)linha.width, (int)rh, (Color){242, 194, 48, 70});
            DrawRectangleLinesEx(linha, 2, EST_AMARELO);
        }
        if (clicado && CheckCollisionPointRec(GetMousePosition(), linha)) {
            est_hover = 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) *clicado = i;
        }
        float taxa = v[i].trucos > 0 ? ((float)v[i].vezesCorridas / v[i].trucos) * 100.0f : -1.0f; /* -1 = nunca recebeu truco */
        char t[80], nome[110];
        Color cr = (i == 0) ? EST_AMARELO : EST_CREME;
        if (modo == 1 && i == 0 && v[i].vezesCorridas > 0) cr = (Color){240, 110, 90, 255};
        snprintf(t, sizeof t, "%dº", i + 1);
        est_texto_neg(t, r.x + 14, y + 4, 17, cr);
        est_capitaliza(v[i].nome, nome, sizeof nome);
        BeginScissorMode((int)r.x + 52, (int)y, (modo == 0) ? 240 : 250, (int)rh);
        est_texto(nome, r.x + 56, y + 4, 17, EST_CREME);
        EndScissorMode();
        if (modo == 0) {
            snprintf(t, sizeof t, "%d", v[i].maosGanhas);   est_texto_direita(t, r.x + 380, y + 4, 17, EST_CREME);
            snprintf(t, sizeof t, "%d", v[i].trucos);       est_texto_direita(t, r.x + 460, y + 4, 17, EST_CREME);
            snprintf(t, sizeof t, "%d", v[i].vezesCorridas); est_texto_direita(t, r.x + 540, y + 4, 17, EST_CREME);
        } else {
            snprintf(t, sizeof t, "%d", v[i].trucos);        est_texto_direita(t, r.x + 378, y + 4, 17, EST_CREME);
            snprintf(t, sizeof t, "%d", v[i].vezesCorridas); est_texto_direita(t, r.x + 450, y + 4, 17, EST_CREME);
            if (taxa < 0) est_texto_direita("--", r.x + 552, y + 4, 17, EST_CINZA); /* nunca recebeu pedido: não há taxa */
            else {
                snprintf(t, sizeof t, "%.1f%%", taxa);
                est_texto_direita(t, r.x + 552, y + 4, 17, (taxa >= 50.0f) ? (Color){240, 110, 90, 255} : EST_CREME);
            }
        }
    }
    if (n > vis) est_texto_centro("role o mouse para ver mais", r.x + r.width / 2, r.y + r.height - 22, 13, EST_CINZA);
}

static void ui_mural_recarrega(tp_mural *ranking, tp_mural *vergonha) {
    carregarMural(ranking);
    ordernarMural(ranking); /* mais mãos ganhas primeiro */
    *vergonha = *ranking;
    qsort(vergonha->fregueses, vergonha->quantidade, sizeof(tp_fregues), ui_cmp_vergonha);
}

/* placar == NULL: mural geral (usado na tela inicial). Com placar: mural da partida que acabou.
 * Nas duas dá para selecionar um jogador (clicando no nome) e removê-lo, ou limpar o mural inteiro. */
static void ui_mural(int *placar, const tp_mao_cara *maoCara, const char *rotuloSair) {
    static tp_mural ranking, vergonha;
    ui_mural_recarrega(&ranking, &vergonha);

    char sel[100] = "";
    int off = 0, sair = 0;
    while (!sair) {
        int n = ranking.quantidade;
        int vis = UI_MURAL_VIS;
        int maxOff = n > vis ? n - vis : 0;
        off -= (int)GetMouseWheelMove();
        if (IsKeyPressed(KEY_DOWN)) off++;
        if (IsKeyPressed(KEY_UP)) off--;
        if (off < 0) off = 0;
        if (off > maxOff) off = maxOff;

        int clicRank = -1, clicVerg = -1, acao = 0;
        est_begin();
        Rectangle p = ui_painel_grande();
        est_painel(p);
        est_texto_neg_centro("MURAL", p.x + p.width / 2, p.y + 14, 40, EST_AMARELO);
        char tmp[200];
        if (placar) { /* mural da partida que acabou: placar e mão mais cara, em duas linhas */
            snprintf(tmp, sizeof tmp, "Placar final:  Dupla 1 [%d]  x  [%d] Dupla 2", placar[0], placar[1]);
            est_texto_centro(tmp, p.x + p.width / 2, p.y + 58, EST_RETRATO ? 20 : 22, EST_CREME);
            if (maoCara && maoCara->numero > 0)
                snprintf(tmp, sizeof tmp, "Mão mais cara: a %dª, valeu %d ponto(s) e foi ganha pela Dupla %d",
                         maoCara->numero, maoCara->valor, maoCara->dupla);
            else
                snprintf(tmp, sizeof tmp, "Nenhuma mão foi jogada.");
            est_texto_centro(tmp, p.x + p.width / 2, p.y + 88, 18, EST_CREME);
        } else {
            est_texto_centro("Ranking geral de todas as partidas jogadas no Bar do Pato", p.x + p.width / 2, p.y + (EST_RETRATO ? 66 : 70), EST_RETRATO ? 19 : 22, EST_CREME);
        }
        int rt = EST_RETRATO;
        float lx = rt ? p.x + (p.width - 570) / 2 : p.x + 24;
        Rectangle lr1 = rt ? (Rectangle){lx, p.y + 150, 570, 350} : (Rectangle){p.x + 24, p.y + 120, 570, 350};
        Rectangle lr2 = rt ? (Rectangle){lx, p.y + 520, 570, 350} : (Rectangle){p.x + p.width - 594, p.y + 120, 570, 350};
        ui_mural_lista(lr1, "RANKING DE MÃOS GANHAS", EST_AMARELO, ranking.fregueses, n, off, 0, sel, &clicRank);
        ui_mural_lista(lr2, "MURAL DA VERGONHA", (Color){240, 110, 90, 255}, vergonha.fregueses, n, off, 1, sel, &clicVerg);
        if (clicRank >= 0) snprintf(sel, sizeof sel, "%s", ranking.fregueses[clicRank].nome);
        if (clicVerg >= 0) snprintf(sel, sizeof sel, "%s", vergonha.fregueses[clicVerg].nome);
        if (sel[0]) {
            char nome[110];
            est_capitaliza(sel, nome, sizeof nome);
            snprintf(tmp, sizeof tmp, "Selecionado: %s", nome);
            est_texto_centro(tmp, p.x + p.width / 2, p.y + (rt ? 890 : 486), 17, EST_AMARELO);
        } else {
            est_texto_centro("Clique no nome de um jogador para selecioná-lo (e poder removê-lo do mural).", p.x + p.width / 2, p.y + (rt ? 890 : 486), 16, EST_CINZA);
        }
        est_texto_centro("Mural da vergonha: taxa de quem correu do truco (corridas ÷ trucos recebidos).", p.x + p.width / 2, p.y + (rt ? 914 : 510), 15, EST_CINZA);
        float by = p.y + p.height - 70;
        Rectangle bRem = rt ? (Rectangle){p.x + 24, by - 62, (p.width - 64) / 2, 50} : (Rectangle){p.x + 24, by, 270, 50};
        Rectangle bLim = rt ? (Rectangle){p.x + 40 + (p.width - 64) / 2, by - 62, (p.width - 64) / 2, 50} : (Rectangle){p.x + 310, by, 230, 50};
        Rectangle bVolt = rt ? (Rectangle){p.x + 24, by, p.width - 48, 50} : (Rectangle){p.x + p.width - 276, by, 240, 50};
        if (est_botao_ex(bRem, "Remover selecionado", 19, (Color){150, 70, 40, 255}, sel[0] != 0)) acao = 1;
        if (est_botao_ex(bLim, "Limpar mural", 19, EST_VERMELHO, n > 0)) acao = 2;
        if (est_botao(bVolt, rotuloSair, 20, EST_VERDE)) sair = 1;
        est_end();
        if (ui_esc_sair()) sair = 1; /* ESC volta para a página inicial (só quando aberto pelo menu) */

        if (acao == 1 || acao == 2) { /* pede confirmação antes de apagar */
            const char *ops[2] = {"Cancelar", "Sim, apagar"};
            char pergunta[200], nome[110];
            if (acao == 1) {
                est_capitaliza(sel, nome, sizeof nome);
                snprintf(pergunta, sizeof pergunta, "Remover %s do mural?", nome);
            } else {
                snprintf(pergunta, sizeof pergunta, "Apagar TODOS os registros do mural? Isso não pode ser desfeito.");
            }
            if (ui_escolha(pergunta, ops, 2) == 1) {
                if (acao == 1) removerDoMural(sel);
                else limparMural();
                sel[0] = 0;
                ui_mural_recarrega(&ranking, &vergonha);
                off = 0;
            }
            ui_esc_pedido = 0;
        }
    }
}

/* ===================================================================== */
/*                               CADERNETA                               */
/* ===================================================================== */
static void ui_cad_coleta(struct NO *no, tp_caderneta *v, int *k, int max) {
    if (!no || *k >= max) return;
    ui_cad_coleta(no->esq, v, k, max);
    if (*k < max) v[(*k)++] = no->info;   /* em ordem = ordem alfabética */
    ui_cad_coleta(no->dir, v, k, max);
}

static void ui_caderneta(ArvAVL *cad) {
    int total = totalNOsABB(cad);
    tp_caderneta *todos = (tp_caderneta *)malloc(sizeof(tp_caderneta) * (total > 0 ? total : 1));
    tp_caderneta *lista = (tp_caderneta *)malloc(sizeof(tp_caderneta) * (total > 0 ? total : 1));
    if (!todos || !lista) { free(todos); free(lista); return; }
    int n = 0;
    if (cad) ui_cad_coleta(*cad, todos, &n, total);

    char busca[50] = "";
    int off = 0, sair = 0;
    while (!sair) {
        /* filtra pelo texto digitado */
        int m = 0;
        for (int i = 0; i < n; i++) if (busca[0] == 0 || strstr(todos[i].nome, busca)) lista[m++] = todos[i];
        int vis = EST_RETRATO ? 22 : 10;
        int maxOff = m > vis ? m - vis : 0;
        off -= (int)GetMouseWheelMove();
        if (IsKeyPressed(KEY_DOWN)) off++;
        if (IsKeyPressed(KEY_UP)) off--;
        if (off < 0) off = 0;
        if (off > maxOff) off = maxOff;

        est_begin();
        Rectangle p = ui_painel_grande();
        est_painel(p);
        est_texto_neg_centro("CADERNETA", p.x + p.width / 2, p.y + 14, 40, EST_AMARELO);
        est_texto("Buscar jogador:", p.x + 36, p.y + 82, 18, EST_CREME);
        Rectangle caixa = {p.x + 190, p.y + 72, p.width - 226 > 380 ? 380 : p.width - 226, 44};
        DrawRectangleRounded(caixa, 0.2f, 8, (Color){250, 245, 232, 255});
        char tmp[120];
        snprintf(tmp, sizeof tmp, "%s%s", busca, (((int)(GetTime() * 2)) % 2 == 0) ? "|" : "");
        est_texto_neg(tmp, caixa.x + 12, caixa.y + 8, 24, (Color){25, 25, 30, 255});
        ui_edita_texto(busca, 40, 1);

        int rt = EST_RETRATO;
        float c1 = p.x + p.width * 0.583f, c2 = p.x + p.width * 0.708f, c3 = p.x + p.width * 0.858f, c4 = p.x + p.width * 0.967f;
        float hy = p.y + 132;
        est_texto_neg("Jogador", p.x + 40, hy, 16, EST_AMARELO);
        est_texto_direita(rt ? "Part." : "Partidas", c1, hy, rt ? 14 : 16, EST_AMARELO);
        est_texto_direita(rt ? "Mãos" : "Mãos ganhas", c2, hy, rt ? 14 : 16, EST_AMARELO);
        est_texto_direita(rt ? "Trucos" : "Trucos pedidos", c3, hy, rt ? 14 : 16, EST_AMARELO);
        est_texto_direita(rt ? "Correu" : "Corridas", c4, hy, rt ? 14 : 16, EST_AMARELO);
        DrawRectangle((int)p.x + 24, (int)hy + 26, (int)p.width - 48, 2, (Color){255, 255, 255, 50});
        float rh = 34, y0 = hy + 34;
        vis = (int)((p.y + p.height - 96 - y0) / rh);
        if (vis < 4) vis = 4;
        if (m == 0) {
            est_texto_centro(n == 0 ? "A caderneta está vazia." : "Nenhum jogador encontrado.", p.x + p.width / 2, y0 + 40, 20, EST_CINZA);
        }
        for (int k = 0; k < vis && off + k < m; k++) {
            tp_caderneta *c = &lista[off + k];
            float y = y0 + k * rh;
            if (k % 2 == 0) DrawRectangle((int)p.x + 24, (int)y, (int)p.width - 48, (int)rh, (Color){255, 255, 255, 18});
            char nome[60], t[40];
            est_capitaliza(c->nome, nome, sizeof nome);
            BeginScissorMode((int)p.x + 36, (int)y, (int)(p.width * 0.5f), (int)rh);
            est_texto(nome, p.x + 40, y + 6, 20, EST_CREME);
            EndScissorMode();
            snprintf(t, sizeof t, "%d", c->partidasJogadas);  est_texto_direita(t, c1, y + 6, 20, EST_CREME);
            snprintf(t, sizeof t, "%d", c->maosGanhas);       est_texto_direita(t, c2, y + 6, 20, EST_CREME);
            snprintf(t, sizeof t, "%d", c->trucosPedidos);    est_texto_direita(t, c3, y + 6, 20, EST_CREME);
            snprintf(t, sizeof t, "%d", c->quantasCorridas);  est_texto_direita(t, c4, y + 6, 20, EST_CREME);
        }
        if (m > vis) est_texto("role o mouse para ver mais", p.x + 40, p.y + p.height - 54, 15, EST_CINZA);
        if (est_botao((Rectangle){p.x + p.width - 276, p.y + p.height - 70, 240, 50}, "Voltar", 20, EST_VERDE)) sair = 1;
        est_end();
        if (ui_esc_sair()) sair = 1; /* ESC volta para a página inicial */
    }
    free(todos);
    free(lista);
}

/* ===================================================================== */
/*                           FIM DE PARTIDA                              */
/* ===================================================================== */
static void ui_banner_vitoria(int dupla, int *placar) {
    char nomes[160], tmp[200];
    ui_nomes_dupla(g_ui.fila, dupla, nomes, sizeof nomes);
    int ok = 0;
    while (!ok) {
        est_begin();
        float bw = EST_LARGURA - 80;
        if (bw > 800) bw = 800;
        Rectangle p = {(EST_LARGURA - bw) / 2, EST_RETRATO ? (EST_ALTURA - 410) / 2.0f : 150, bw, 410};
        est_painel(p);
        float cx = p.x + p.width / 2;
        est_texto_neg_centro("FIM DE PARTIDA!", cx, p.y + 24, 46, EST_AMARELO);
        snprintf(tmp, sizeof tmp, "Parabéns, Dupla %d!", dupla);
        est_texto_neg_centro(tmp, cx, p.y + 96, 42, est_cor_dupla(dupla));
        est_texto_centro(nomes, cx, p.y + 152, 28, EST_CREME);
        est_texto_centro("Vocês venceram a partida!!!", cx, p.y + 196, 24, EST_CREME);
        snprintf(tmp, sizeof tmp, "Dupla 1 [%d]  x  [%d] Dupla 2", placar[0], placar[1]);
        est_texto_neg_centro(tmp, cx, p.y + 250, 32, EST_CREME);
        if (est_botao((Rectangle){cx - 170, p.y + 316, 340, 58}, "Ver o VAR", 24, EST_VERDE)) ok = 1;
        est_end();
    }
}

#define UI_POS_MENU 0
#define UI_POS_REVANCHE 1

/* Depois que alguma dupla faz 12 pontos: a partida acabou, o fundo do jogo é trocado,
 * e aparecem o VAR e o MURAL. Retorna UI_POS_REVANCHE (jogar de novo) ou UI_POS_MENU. */
static int ui_pos_partida(int dupla, int *placar, tp_listad *var, ArvAVL *cad, tp_mao_cara maoCara) {
    g_ui.ativo = 0; /* a mesa sai de cena */
    g_ui.mesaQuebrada = 0;
    g_ui.animando = 0;
    est_sortear_fundo_jogo(); /* <- único momento em que a imagem de fundo do jogo muda */
    est_usar_fundo(EST_FUNDO_JOGO);
    ui_banner_vitoria(dupla, placar);
    ui_var(var, "Ver o Mural");
    ui_mural(placar, &maoCara, "Continuar");
    const char *ops[5] = {"Jogar de novo (mesmos jogadores)", "Rever o VAR", "Rever o Mural", "Ver a Caderneta", "Voltar ao menu"};
    for (;;) {
        int e = ui_escolha("O que vocês querem fazer agora?", ops, 5);
        if (e == 0) return UI_POS_REVANCHE;
        if (e == 1) ui_var(var, "Voltar");
        if (e == 2) ui_mural(placar, &maoCara, "Voltar");
        if (e == 3) ui_caderneta(cad);
        if (e == 4) return UI_POS_MENU;
    }
}

#endif
