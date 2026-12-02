/*======================= TRUCO ONLINE: TELAS DE SALA E A PARTIDA =======================
 * Só é compilado na versão do navegador (veja rede.h). O caminho é:
 *   menu -> criar ou entrar -> nome e personagem -> sala de espera -> partida
 * Durante a partida tudo é o jogo de sempre: quem muda o comportamento são os ganchos de rede
 * que estão dentro de ui.h (ui_turno, ui_escolha, ui_escolha_carta, ui_skill_check e ui_aviso).
 */
#ifndef ui_online_h
#define ui_online_h
#include "rede.h"
#include "ui.h"

/* As duas vivem em main.c, logo abaixo deste include */
static tp_listad *g_listaVAR_atual;
static int partida(ArvAVL *CADERNETA, tp_fila *JOGADORES);

#ifdef TRUCO_REDE

/* Painel padrão dessas telas */
static Rectangle ui_on_painel(float h) {
    float w = EST_RETRATO ? EST_LARGURA - 40.0f : 560.0f;
    return (Rectangle){(EST_LARGURA - w) / 2, (EST_ALTURA - h) / 2, w, h};
}

/* ------------------------------------------------------------------ */
/*                 Teclado de 4 letras para o código                   */
/* ------------------------------------------------------------------ */
static int ui_on_pede_texto(const char *titulo, const char *dica, const char *botao, char *buf, int min, int max) {
    const char *tec = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    int n = (int)strlen(tec);
    buf[0] = 0;
    for (;;) {
        int len = (int)strlen(buf);
        Rectangle p = ui_on_painel(EST_RETRATO ? 640 : 560);
        float cx = p.x + p.width / 2;
        est_begin();
        est_painel(p);
        est_texto_neg_centro(titulo, cx, p.y + 20, 32, EST_AMARELO);
        est_texto_centro(dica, cx, p.y + 66, 17, EST_CREME);
        Rectangle caixa = {p.x + 40, p.y + 100, p.width - 80, 62};
        DrawRectangleRounded(caixa, 0.18f, 8, (Color){28, 22, 18, 235});
        DrawRectangleLinesEx(caixa, 2, EST_AMARELO);
        if (len) est_texto_neg_centro(buf, cx, caixa.y + 8, 44, EST_CREME);
        else est_texto_centro("(vazio)", cx, caixa.y + 20, 20, EST_CINZA);

        float ty = caixa.y + 78, kw = (p.width - 80 - 8 * 6) / 9.0f, kh = EST_RETRATO ? 58 : 44;
        for (int i = 0; i < n; i++) {
            int l = i / 9, c = i % 9;
            Rectangle r = {p.x + 40 + c * (kw + 6), ty + l * (kh + 6), kw, kh};
            char u[2] = {tec[i], 0};
            if (est_botao_ex(r, u, EST_RETRATO ? 26 : 21, (Color){70, 58, 50, 255}, len < max) && len < max) {
                buf[len] = tec[i];
                buf[len + 1] = 0;
            }
        }
        float by = ty + 4 * (kh + 6) + 10;
        if (est_botao_ex((Rectangle){p.x + 40, by, p.width / 2 - 50, 52}, "Apagar", 20, EST_VERMELHO, len > 0) && len > 0)
            buf[len - 1] = 0;
        int ok = est_botao_ex((Rectangle){cx + 10, by, p.width / 2 - 50, 52}, botao, 22, EST_VERDE, len >= min);

        for (int ch = GetCharPressed(); ch; ch = GetCharPressed()) {
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            if (len < max && ch < 128 && strchr(tec, ch)) { buf[len] = (char)ch; buf[++len] = 0; }
        }
        if (IsKeyPressed(KEY_BACKSPACE) && len > 0) buf[len - 1] = 0;
        if (len >= min && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) ok = 1;
        est_end();
        if (ok) return 1;
        if (ui_esc_sair()) return 0;
    }
}

/* ------------------------------------------------------------------ */
/*                      Criar sala ou entrar?                          */
/* ------------------------------------------------------------------ */
static int ui_on_inicio(void) {
    for (;;) {
        Rectangle p = ui_on_painel(EST_RETRATO ? 520 : 440);
        float cx = p.x + p.width / 2;
        int sel = 0;
        est_begin();
        est_painel(p);
        est_texto_neg_centro("Truco online", cx, p.y + 24, 40, EST_AMARELO);
        est_texto_centro("Quatro pessoas, cada uma no seu aparelho.", cx, p.y + 84, 19, EST_CREME);
        est_texto_centro("Um cria a sala e passa o código para os outros três.", cx, p.y + 112, 17, EST_CINZA);
        if (est_botao((Rectangle){p.x + 50, p.y + 160, p.width - 100, 62}, "Criar uma sala", 24, EST_VERDE)) sel = 1;
        if (est_botao((Rectangle){p.x + 50, p.y + 238, p.width - 100, 62}, "Entrar com um código", 24, (Color){45, 95, 130, 255})) sel = 2;
        if (est_botao((Rectangle){p.x + 50, p.y + 320, p.width - 100, 54}, "Voltar", 20, (Color){70, 58, 50, 255})) sel = 3;
        est_end();
        if (sel == 3 || ui_esc_sair()) return 0;
        if (sel) return sel;
    }
}

/* ------------------------------------------------------------------ */
/*         Telinha de recado (conectando, erro, esperando...)          */
/* ------------------------------------------------------------------ */
static void ui_on_recado(const char *titulo, const char *texto) {
    for (;;) {
        Rectangle p = ui_on_painel(EST_RETRATO ? 420 : 320);
        float cx = p.x + p.width / 2;
        est_begin();
        est_painel(p);
        est_texto_neg_centro(titulo, cx, p.y + 24, 32, EST_AMARELO);
        est_quebra(texto, p.x + 30, p.y + 86, p.width - 60, 19, EST_CREME, 1);
        int ok = est_botao((Rectangle){p.x + 50, p.y + p.height - 78, p.width - 100, 54}, "Voltar", 22, EST_VERDE);
        est_end();
        if (ok || ui_esc_sair()) return;
    }
}

/* ------------------------------------------------------------------ */
/*                        Sala de espera                               */
/* ------------------------------------------------------------------ */
/* Devolve 1 quando a partida vai começar, 0 se desistiu ou deu problema. */
static int ui_on_sala(void) {
    for (;;) {
        rede_bombear();
        if (rede_comecou) return 1;
        if (rede_estado() == 2) { ui_on_recado("Conexão caiu", "Perdi a ligação com o servidor. Tente de novo em instantes."); return 0; }
        if (rede_erro[0]) { ui_on_recado("Não deu", rede_erro); return 0; }

        int cheio = (rede_lobby_n >= REDE_LUGARES);
        int dono = (rede_lugar == 0);
        Rectangle p = ui_on_painel(EST_RETRATO ? 760 : 600);
        float cx = p.x + p.width / 2;
        int comecar = 0, sair = 0;
        est_begin();
        est_painel(p);
        est_texto_neg_centro("Sala", cx, p.y + 18, 28, EST_CREME);
        est_texto_neg_centro(rede_sala[0] ? rede_sala : "....", cx, p.y + 52, 72, EST_AMARELO);
        est_texto_centro("Passe esse código (e a senha) para os seus amigos.", cx, p.y + 136, 18, EST_CINZA);

        for (int i = 0; i < REDE_LUGARES; i++) {
            Rectangle r = {p.x + 40, p.y + 176 + i * 76, p.width - 80, 64};
            int tem = rede_lobby[i][0] != 0;
            DrawRectangleRounded(r, 0.2f, 8, (Color){28, 22, 18, tem ? 235 : 150});
            DrawRectangleLinesEx(r, 2, i == rede_lugar ? EST_AMARELO : (Color){110, 92, 74, 255});
            if (tem) {
                int ip = rede_lobby_pers[i];
                if (ip >= 0 && ip < PERS_N && pers[ip].icone_ok) {
                    Rectangle ic = {r.x + 8, r.y + 8, 48, 48};
                    DrawTexturePro(pers[ip].icone, (Rectangle){0, 0, (float)pers[ip].icone.width, (float)pers[ip].icone.height},
                                   ic, (Vector2){0, 0}, 0.0f, WHITE);
                }
                char nome[60];
                est_capitaliza(rede_lobby[i], nome, sizeof nome);
                est_texto_neg(nome, r.x + 68, r.y + 12, 24, EST_CREME);
                char d[60];
                snprintf(d, sizeof d, "Dupla %d%s", (i % 2 == 0) ? 1 : 2, i == rede_lugar ? "  -  você" : "");
                est_texto(d, r.x + 68, r.y + 40, 16, est_cor_dupla((i % 2 == 0) ? 1 : 2));
            } else {
                est_texto("esperando jogador...", r.x + 16, r.y + 20, 20, (Color){150, 135, 118, 255});
            }
        }

        float by = p.y + 176 + 4 * 76 + 12;
        if (dono) {
            if (est_botao_ex((Rectangle){p.x + 40, by, p.width - 80, 58},
                             cheio ? "Começar a partida" : "Faltam jogadores", 23, EST_VERDE, cheio)) comecar = 1;
        } else {
            est_texto_centro(cheio ? "Esperando o dono da sala começar..." : "Esperando os outros entrarem...",
                             cx, by + 18, 19, EST_CREME);
        }
        if (est_botao((Rectangle){p.x + 40, by + 70, p.width - 80, 46}, "Sair da sala", 19, EST_VERMELHO)) sair = 1;
        est_end();

        if (comecar) rede_enviar("comecar|0");
        if (sair || ui_esc_sair()) return 0;
    }
}

/* ------------------------------------------------------------------ */
/*                       A partida online                              */
/* ------------------------------------------------------------------ */
static void jogar_online(ArvAVL *CADERNETA) {
    char nome[50] = "", cod[16] = "";
    int meuPers = -1;
    char ocupados[PERS_N];
    memset(ocupados, 0, sizeof ocupados);

    rede_zera();
    rede_on = 0;
    rede_lugar = -1;
    ui_reset_jogo();

    int modo = ui_on_inicio();
    if (!modo) return;
    char senha[16] = "";
    if (modo == 1) { /* o código da sala vem do servidor; aqui só se escolhe a senha */
        if (!ui_on_pede_texto("Senha da sala", "Escolha uma senha de até 8 (ou deixe vazio para a sala não ter senha).", "Criar a sala", senha, 0, 8)) return;
    } else {
        if (!ui_on_pede_texto("Entrar em uma sala", "Digite o código de 4 letras que o dono da sala passou.", "Próximo", cod, 4, 4)) return;
        if (!ui_on_pede_texto("Senha da sala", "Digite a senha da sala (vazio se ela não tem senha).", "Entrar", senha, 0, 8)) return;
    }

    /* ESC daqui em diante volta para a página inicial e desliga a rede */
    if (UI_SETJMP(ui_voltar_menu) != 0) {
        ui_voltar_armado = 0;
        est_em_esc = 0;
        rede_on = 0;
        rede_fechar();
        if (g_listaVAR_atual) { libera_listad(g_listaVAR_atual); g_listaVAR_atual = NULL; }
        ui_reset_jogo();
        est_usar_fundo(EST_FUNDO_INICIO);
        return;
    }
    ui_voltar_armado = 2;

    ui_nome_personagem("Jogar online",
                       "Digite o seu nome e escolha o seu personagem. Depois você vai para a sala de espera.",
                       nome, 40, &meuPers, ocupados);

    /* ---- conectar ----
     * O servidor grátis do Render dorme quando ninguém joga. Enquanto acorda (30 a 60 segundos) ele
     * recusa a conexão, então o jogo continua tentando de 2 em 2 segundos por até 100 segundos. */
    rede_conectar();
    double t0 = GetTime(), proxima = 0;
    int tentativas = 1;
    for (;;) {
        int e = rede_estado();
        double dec = GetTime() - t0;
        if (e == 1) break;
        if (e == 2 && proxima == 0) proxima = GetTime() + 2.0; /* caiu: marca a próxima tentativa */
        if (e == 2 && GetTime() >= proxima && dec <= 100.0) {
            rede_fechar();
            rede_conectar();
            proxima = 0;
            tentativas++;
        } else if (e == 3 || dec > 100.0) {
            ui_voltar_armado = 0;
            ui_on_recado("Sem conexão",
                         e == 3 ? "Esta versão não tem um servidor configurado. Avise quem montou o jogo."
                                : "Não consegui falar com o servidor do Truco depois de 100 segundos.\n\nConfira se o servidor está no ar no Render e tente de novo.");
            rede_fechar();
            ui_reset_jogo();
            return;
        }
        char t[200];
        if (dec < 6) snprintf(t, sizeof t, "Conectando ao servidor...");
        else snprintf(t, sizeof t, "Acordando o servidor...\n\nO servidor grátis dorme quando ninguém joga e leva até 1 minuto para acordar. Pode esperar: o jogo continua tentando.\n\nTentativa %d  (%d s)", tentativas, (int)dec);
        Rectangle p = ui_on_painel(EST_RETRATO ? 420 : 340);
        est_begin();
        est_painel(p);
        est_texto_neg_centro("Truco online", p.x + p.width / 2, p.y + 24, 32, EST_AMARELO);
        est_quebra(t, p.x + 30, p.y + 86, p.width - 60, 19, EST_CREME, 1);
        est_end();
    }

    /* ---- confere se o servidor é o novo (o antigo não entende senha e trocaria os nomes) ---- */
    rede_enviar("ver|2");
    double tv = GetTime();
    while (rede_versao < 2) {
        rede_bombear();
        if (rede_estado() != 1 || GetTime() - tv > 4.0) {
            ui_voltar_armado = 0;
            ui_on_recado("Servidor desatualizado",
                         "O servidor do Truco está rodando uma versão antiga e não entende as salas com senha.\n\nAtualize o servidor (Deploy) e tente de novo.");
            rede_fechar();
            ui_reset_jogo();
            return;
        }
        Rectangle pv = ui_on_painel(EST_RETRATO ? 380 : 300);
        est_begin();
        est_painel(pv);
        est_texto_neg_centro("Truco online", pv.x + pv.width / 2, pv.y + 24, 32, EST_AMARELO);
        est_quebra("Falando com o servidor...", pv.x + 30, pv.y + 86, pv.width - 60, 19, EST_CREME, 1);
        est_end();
    }

    char msg[160];
    if (modo == 1) snprintf(msg, sizeof msg, "criar|%s|%s|%d", senha, nome, meuPers);
    else           snprintf(msg, sizeof msg, "entrar|%s|%s|%s|%d", cod, senha, nome, meuPers);
    rede_enviar(msg);

    if (!ui_on_sala()) { ui_voltar_armado = 0; rede_fechar(); ui_reset_jogo(); est_usar_fundo(EST_FUNDO_INICIO); return; }

    /* ---- monta a mesa igual nos quatro aparelhos ---- */
    tp_fila JOGADORES;
    inicializaFila(&JOGADORES);
    for (int i = 0; i < REDE_LUGARES; i++) {
        tp_jogador j;
        memset(&j, 0, sizeof j);
        snprintf(j.nome, sizeof j.nome, "%s", rede_nome[i][0] ? rede_nome[i] : "jogador");
        j.personagem = rede_pers[i];
        j.dupla = (i % 2 == 0) ? 1 : 2;
        j.cartasRestantes = 0;
        insereFila(&JOGADORES, j);
    }
    rede_on = 1;
    rede_semear(rede_semente_jogo);
    for (int i = 0; i < REDE_LUGARES; i++) inserir(CADERNETA, rede_nome[i]);  /* entram na caderneta local */
    salvarCaderneta(CADERNETA);
    atualizaPartidasJogadas(CADERNETA, &JOGADORES);
    cadastrarJogadoresMural(&JOGADORES);
    ui_define_assentos(&JOGADORES);
    ui_voltar_armado = 1;

    int revanche;
    do {
        revanche = partida(CADERNETA, &JOGADORES);
        if (!rede_on) break;                       /* alguém caiu: ui_rede_abortar já tratou */
        /* Quem decide a revanche é o dono da sala; os outros esperam a resposta dele. */
        if (rede_lugar == 0) rede_manda_acao(REDE_REVANCHE, revanche ? 1 : 0, 0);
        int v1 = 0, v2 = 0, pronto = 0;
        while (!pronto) {
            Rectangle p = ui_on_painel(EST_RETRATO ? 340 : 260);
            est_begin();
            ui_desenha_jogo(0);
            est_painel(p);
            est_texto_centro(rede_lugar == 0 ? "Avisando os outros..." : "Esperando o dono da sala decidir se tem revanche...",
                             p.x + p.width / 2, p.y + 40, 19, EST_CREME);
            est_end();
            pronto = ui_rede_pega(REDE_REVANCHE, 0, &v1, &v2);
            if (!rede_on) break;
        }
        revanche = rede_on && v1;
        if (revanche) atualizaPartidasJogadas(CADERNETA, &JOGADORES);
    } while (revanche);

    rede_on = 0;
    rede_fechar();
    ui_voltar_armado = 0;
    ui_reset_jogo();
    est_usar_fundo(EST_FUNDO_INICIO);
}

#endif /* TRUCO_REDE */
#endif
