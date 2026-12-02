/*======================= TRUCO ONLINE: CONVERSA COM O SERVIDOR =======================
 *
 * Só existe na versão do navegador (emscripten). No .exe e no APK este arquivo vira um monte de
 * função vazia, e o jogo segue sendo o de sempre, com os 4 na mesma tela.
 *
 * COMO O ONLINE FUNCIONA (passo travado / "lockstep")
 * ---------------------------------------------------
 * O servidor não conhece as regras do truco. Os 4 aparelhos rodam o jogo INTEIRO, cada um por si,
 * e só duas coisas garantem que todos vejam a mesma partida:
 *
 *   1. todos embaralham com a MESMA semente (rede_rand abaixo), então as cartas saem iguais;
 *   2. toda jogada passa pelo servidor, que devolve a mesma sequência para os 4.
 *
 * Quem está na vez envia a jogada e NÃO a aplica na hora: espera ela voltar do servidor, igual aos
 * outros três. Assim ninguém sai na frente e os quatro jogos andam no mesmo passo.
 *
 * Diferenças de relógio não atrapalham: se um celular demora mais para fechar um aviso, ele só
 * chega um pouquinho depois no mesmo ponto. O que precisa bater é a ORDEM das jogadas, não a hora.
 *
 * Uma consequência honesta disso: como cada aparelho roda o jogo inteiro, ele tem na memória as
 * cartas dos outros (a tela nunca mostra, mas estão lá). Para uma partida entre amigos está de bom
 * tamanho; para valer dinheiro não serviria.
 */
#ifndef rede_h
#define rede_h

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "plataforma.h"

#define REDE_LUGARES 4

/* tipos de jogada que trafegam na rede */
#define REDE_TURNO   1   /* v1 = ação (carta/truco/roubar), v2 = índice da carta */
#define REDE_ESCOLHA 2   /* v1 = opção escolhida no painel de perguntas */
#define REDE_CARTA   3   /* v1 = carta escolhida (ou -1 = cancelou) */
#define REDE_SORTE   4   /* v1 = 1 acertou o teste de reflexo, 0 falhou */
#define REDE_REVANCHE 5  /* v1 = 1 quer revanche, 0 não */

static int  rede_on      = 0;    /* 1 = estou numa partida online */
static int  rede_lugar   = -1;   /* meu lugar na mesa (0..3), dado pelo servidor */
static int  rede_caiu    = 0;    /* 1 = alguém saiu e a partida não tem mais como seguir */
static char rede_caiu_nome[40] = "";
static char rede_nome[REDE_LUGARES][50];  /* nome de cada lugar, na ordem oficial */
static int  rede_pers[REDE_LUGARES];      /* personagem de cada lugar */

/* ---- sorteio igual em todos os aparelhos (xorshift32) ----
 * Não dá para usar rand(): cada sistema tem o seu, e bastaria um número diferente para um
 * aparelho embaralhar de outro jeito e a partida inteira desandar. */
static unsigned int rede_rng = 1;
static void rede_semear(unsigned int s) { rede_rng = s ? s : 1; }
static int rede_rand(void) {
    unsigned int x = rede_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rede_rng = x;
    return (int)(x & 0x7fffffff);
}

/* ===================================================================== */
#ifdef TRUCO_WEB
#include <emscripten.h>

/* A conexão em si fica no JavaScript: ele guarda as mensagens numa fila e o C vai buscando. */
EM_JS(void, rede_js_conectar, (void), {
    if (Module.tr && Module.tr.ws) return;
    var end = null;
    try {
        var q = new URLSearchParams(location.search);
        end = q.get('servidor');                     /* ?servidor=ws://... ajuda a testar */
    } catch (e) {}
    if (!end) end = (typeof window !== 'undefined' && window.TRUCO_SERVIDOR) || '';
    if (!end) { Module.tr = { fila: [], estado: 3, ws: null }; return; }
    var t = { fila: [], estado: 0, ws: null };       /* 0 ligando, 1 ligado, 2 caiu, 3 sem endereço */
    Module.tr = t;
    try {
        t.ws = new WebSocket(end);
        t.ws.onopen    = function () { t.estado = 1; };
        t.ws.onmessage = function (e) { String(e.data).split('\n').forEach(function (l) { if (l) t.fila.push(l); }); };
        t.ws.onclose   = function () { if (t.estado !== 3) t.estado = 2; };
        t.ws.onerror   = function () { if (t.estado !== 1) t.estado = 2; };
    } catch (e) { t.estado = 2; }
});

EM_JS(int, rede_js_estado, (void), {
    return (Module.tr ? Module.tr.estado : 0);
});

EM_JS(void, rede_js_enviar, (const char *txt), {
    var t = Module.tr;
    if (!t || !t.ws || t.estado !== 1) return;
    try { t.ws.send(UTF8ToString(txt)); } catch (e) {}
});

/* Copia a próxima mensagem para o buffer do C. Devolve o tamanho, ou -1 se não há nada. */
EM_JS(int, rede_js_pegar, (char *buf, int n), {
    var t = Module.tr;
    if (!t || t.fila.length === 0) return -1;
    var s = t.fila.shift();
    stringToUTF8(s, buf, n);
    return s.length;
});

EM_JS(void, rede_js_fechar, (void), {
    var t = Module.tr;
    if (t && t.ws) { try { t.ws.close(); } catch (e) {} }
    Module.tr = null;
});

static void rede_conectar(void)  { rede_js_conectar(); }
static int  rede_estado(void)    { return rede_js_estado(); }
static void rede_fechar(void)    { rede_js_fechar(); rede_on = 0; rede_lugar = -1; }
static void rede_enviar(const char *txt) { rede_js_enviar(txt); }
static int  rede_pegar(char *buf, int n) { return rede_js_pegar(buf, n); }
#define TRUCO_REDE 1

#elif defined(TRUCO_REDE_TESTE)
/* Usado só pelos testes automáticos fora do navegador: fala com o mesmo servidor por TCP cru,
 * uma mensagem por linha. No jogo de verdade quem faz esse transporte é o WebSocket acima. */
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
static int rede_fd = -1, rede_est = 0;
static char rede_entrada[8192];
static int rede_entrada_n = 0;

static void rede_conectar(void) {
    const char *porta = getenv("TRUCO_TCP");
    if (!porta) { rede_est = 3; return; }
    rede_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)atoi(porta));
    a.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (connect(rede_fd, (struct sockaddr *)&a, sizeof a) != 0) { close(rede_fd); rede_fd = -1; rede_est = 2; return; }
    fcntl(rede_fd, F_SETFL, O_NONBLOCK);
    rede_est = 1;
    rede_entrada_n = 0;
}
static int  rede_estado(void) { return rede_est; }
static void rede_fechar(void) { if (rede_fd >= 0) close(rede_fd); rede_fd = -1; rede_est = 0; rede_entrada_n = 0; }
static void rede_enviar(const char *txt) {
    if (rede_fd < 0) return;
    char m[700];
    int n = snprintf(m, sizeof m, "%s\n", txt);
    if (write(rede_fd, m, (size_t)n) < 0) rede_est = 2;
}
static int rede_pegar(char *buf, int n) {
    if (rede_fd < 0) return -1;
    for (;;) {
        char *nl = (char *)memchr(rede_entrada, '\n', (size_t)rede_entrada_n);
        if (nl) {
            int len = (int)(nl - rede_entrada);
            int cop = len < n - 1 ? len : n - 1;
            memcpy(buf, rede_entrada, (size_t)cop);
            buf[cop] = 0;
            int resto = rede_entrada_n - len - 1;
            memmove(rede_entrada, nl + 1, (size_t)resto);
            rede_entrada_n = resto;
            return cop;
        }
        int r = (int)read(rede_fd, rede_entrada + rede_entrada_n, sizeof rede_entrada - (size_t)rede_entrada_n);
        if (r <= 0) { if (r == 0) rede_est = 2; return -1; }
        rede_entrada_n += r;
    }
}
#define TRUCO_REDE 1

#else  /* .exe e APK: o online não existe, tudo vira enfeite */
static void rede_conectar(void)  {}
static int  rede_estado(void)    { return 3; }
static void rede_fechar(void)    {}
static void rede_enviar(const char *txt) { (void)txt; }
static int  rede_pegar(char *buf, int n) { (void)buf; (void)n; return -1; }
#endif

/* ===================================================================== */
/*                     Mensagens que chegam do servidor                   */
/* ===================================================================== */
/* As mensagens são texto com campos separados por |. Esta função parte a linha em pedaços. */
static int rede_partes(char *linha, char *campo[], int max) {
    int n = 0;
    campo[n++] = linha;
    for (char *p = linha; *p && n < max; p++)
        if (*p == '|') { *p = 0; campo[n++] = p + 1; }
    return n;
}

/* Jogadas já recebidas e ainda não aplicadas pelo jogo. */
typedef struct { int lugar, tipo, v1, v2; } RedeAcao;
static RedeAcao rede_fila[64];
static int rede_fila_n = 0;

/* Avisos que as telas de sala querem ver (lobby, começar, erro). */
static char rede_sala[16] = "";
static char rede_lobby[REDE_LUGARES][50];
static int  rede_lobby_pers[REDE_LUGARES];
static int  rede_lobby_n = 0;
static int  rede_comecou = 0;
static unsigned int rede_semente_jogo = 0;
static char rede_erro[120] = "";
static int  rede_versao = 0; /* versao do servidor (resposta de "ver") */

static void rede_zera(void) {
    rede_fila_n = 0;
    rede_comecou = 0;
    rede_caiu = 0;
    rede_erro[0] = 0;
    rede_sala[0] = 0;
    rede_versao = 0;
    rede_lobby_n = 0;
    rede_caiu_nome[0] = 0;
    for (int i = 0; i < REDE_LUGARES; i++) { rede_lobby[i][0] = 0; rede_lobby_pers[i] = -1; }
}

/* Lê "nome,personagem" */
static void rede_le_jogador(const char *txt, char *nome, size_t n, int *pers) {
    const char *v = strchr(txt, ',');
    if (!v) { snprintf(nome, n, "%s", txt); *pers = -1; return; }
    size_t len = (size_t)(v - txt);
    if (len >= n) len = n - 1;
    memcpy(nome, txt, len);
    nome[len] = 0;
    *pers = atoi(v + 1);
}

/* Lê tudo o que chegou. Chamar uma vez por frame. */
static void rede_bombear(void) {
    char buf[600];
    while (rede_pegar(buf, sizeof buf) >= 0) {
        char *c[12];
        int n = rede_partes(buf, c, 12);
        if (n < 1) continue;

        if (!strcmp(c[0], "ver") && n >= 2) {
            rede_versao = atoi(c[1]);
        } else if (!strcmp(c[0], "sala") && n >= 3) {
            snprintf(rede_sala, sizeof rede_sala, "%s", c[1]);
            rede_lugar = atoi(c[2]);
        } else if (!strcmp(c[0], "lobby") && n >= 2) {
            rede_lobby_n = atoi(c[1]);
            for (int i = 0; i < REDE_LUGARES; i++) {
                if (2 + i < n) rede_le_jogador(c[2 + i], rede_lobby[i], sizeof rede_lobby[i], &rede_lobby_pers[i]);
                else { rede_lobby[i][0] = 0; rede_lobby_pers[i] = -1; }
            }
        } else if (!strcmp(c[0], "comecar") && n >= 2) {
            rede_semente_jogo = (unsigned int)strtoul(c[1], NULL, 10);
            for (int i = 0; i < REDE_LUGARES && 2 + i < n; i++)
                rede_le_jogador(c[2 + i], rede_nome[i], sizeof rede_nome[i], &rede_pers[i]);
            rede_comecou = 1;
        } else if (!strcmp(c[0], "a") && n >= 5) {
            if (rede_fila_n < (int)(sizeof rede_fila / sizeof rede_fila[0])) {
                RedeAcao *a = &rede_fila[rede_fila_n++];
                a->lugar = atoi(c[1]); a->tipo = atoi(c[2]); a->v1 = atoi(c[3]); a->v2 = atoi(c[4]);
            }
        } else if (!strcmp(c[0], "saiu") && n >= 2) {
            rede_caiu = 1;
            snprintf(rede_caiu_nome, sizeof rede_caiu_nome, "%s", n >= 3 ? c[2] : "Um jogador");
        } else if (!strcmp(c[0], "erro") && n >= 2) {
            snprintf(rede_erro, sizeof rede_erro, "%s", c[1]);
        }
    }
}

/* Tira da fila a primeira jogada do tipo pedido (lugar < 0 = de qualquer um). */
static int rede_colhe(int tipo, int lugar, RedeAcao *saida) {
    for (int i = 0; i < rede_fila_n; i++) {
        if (rede_fila[i].tipo != tipo) continue;
        if (lugar >= 0 && rede_fila[i].lugar != lugar) continue;
        *saida = rede_fila[i];
        for (int k = i + 1; k < rede_fila_n; k++) rede_fila[k - 1] = rede_fila[k];
        rede_fila_n--;
        return 1;
    }
    return 0;
}

static void rede_manda_acao(int tipo, int v1, int v2) {
    char m[64];
    snprintf(m, sizeof m, "a|%d|%d|%d", tipo, v1, v2);
    rede_enviar(m);
}

/* Em que lugar está o jogador com este nome (-1 se não achar) */
static int rede_lugar_de(const char *nome) {
    for (int i = 0; i < REDE_LUGARES; i++)
        if (rede_nome[i][0] && strcmp(rede_nome[i], nome) == 0) return i;
    return -1;
}

#endif
