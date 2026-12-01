/*======================= BIBLIOTECA DE PERSONAGENS =======================*/
/* Cada jogador escolhe um personagem na hora de digitar o nome. O personagem aparece sentado em um canto
 * da mesa e fala nos momentos do jogo: ao ser escolhido, ao pedir truco, ao aumentar (seis/doze),
 * ao aceitar, ao correr e em frases aleatórias enquanto o jogo rola.
 * Arquivos: personagens/<pasta>/icone.png, cadeira.png e frase|pedir|retruco|aceitar|recusar.ogg */
#ifndef personagens_h
#define personagens_h
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"
#include "tipos.h"
#include "fila.h"
#include "estetica.h"

#define PERS_N 10

/* Tipos de fala (cada personagem tem um áudio para cada um) */
enum { PERS_FRASE, PERS_PEDIR, PERS_RETRUCO, PERS_ACEITAR, PERS_RECUSAR, PERS_NFALAS };

/* Frases aleatórias: chance de cada rodada ter 0, 1 ou 2 personagens falando (nunca mais de 2) */
#define PERS_CHANCE_0 58   /* % de rodadas em silêncio */
#define PERS_CHANCE_1 30   /* % de rodadas com 1 fala (o resto, 12%, tem 2) */

typedef struct {
    const char *pasta;     /* pasta dentro de "personagens/" */
    const char *nome;      /* nome completo */
    const char *curto;     /* nome curto (embaixo do ícone) */
    Texture2D icone, cadeira;
    int icone_ok, cadeira_ok;
    Sound fala[PERS_NFALAS];
    int fala_ok[PERS_NFALAS];
} tp_personagem;

static tp_personagem pers[PERS_N] = {
    {"barbie",    "Barbie",          "Barbie"},
    {"ciclope",   "Ciclope",         "Ciclope"},
    {"crash",     "Crash Bandicoot", "Crash"},
    {"julius",    "Julius",          "Julius"},
    {"sasuke",    "Sasuke",          "Sasuke"},
    {"scooby",    "Scooby-Doo",      "Scooby"},
    {"xaropinho", "Xaropinho",       "Xaropinho"},
    {"malevola",  "Malévola",        "Malévola"},
    {"hatsune",   "Hatsune Miku",    "Miku"},
    {"soussa",    "Soussa",          "Soussa"},
};
static const char *pers_arquivo[PERS_NFALAS] = {"frase", "pedir", "retruco", "aceitar", "recusar"};

/* quem está falando agora (para o balão sobre o personagem) */
static int    pers_falando = -1;
static int    pers_fala_tipo = 0;
static double pers_fala_ini = 0, pers_fala_dur = 0;
static char   pers_fala_rotulo[40] = "";
static int    pers_plano[4] = {0, 0, 0, 0};   /* em quais jogadas da rodada haverá uma frase aleatória */

static void pers_iniciar(void) {
    char caminho[160];
    for (int i = 0; i < PERS_N; i++) {
        snprintf(caminho, sizeof caminho, "personagens/%s/icone.png", pers[i].pasta);
        pers[i].icone = LoadTexture(caminho);
        pers[i].icone_ok = pers[i].icone.width > 0;
        if (pers[i].icone_ok) SetTextureFilter(pers[i].icone, TEXTURE_FILTER_BILINEAR);
        snprintf(caminho, sizeof caminho, "personagens/%s/cadeira.png", pers[i].pasta);
        pers[i].cadeira = LoadTexture(caminho);
        pers[i].cadeira_ok = pers[i].cadeira.width > 0;
        if (pers[i].cadeira_ok) SetTextureFilter(pers[i].cadeira, TEXTURE_FILTER_BILINEAR);
        for (int t = 0; t < PERS_NFALAS; t++) {
            pers[i].fala_ok[t] = 0;
            if (!est_audio_ok) continue;
            snprintf(caminho, sizeof caminho, "personagens/%s/%s.ogg", pers[i].pasta, pers_arquivo[t]);
            pers[i].fala[t] = LoadSound(caminho);
            pers[i].fala_ok[t] = pers[i].fala[t].frameCount > 0;
        }
    }
}

static void pers_finalizar(void) {
    for (int i = 0; i < PERS_N; i++) {
        if (pers[i].icone_ok) UnloadTexture(pers[i].icone);
        if (pers[i].cadeira_ok) UnloadTexture(pers[i].cadeira);
        for (int t = 0; t < PERS_NFALAS; t++) if (pers[i].fala_ok[t]) UnloadSound(pers[i].fala[t]);
        pers[i].icone_ok = pers[i].cadeira_ok = 0;
        for (int t = 0; t < PERS_NFALAS; t++) pers[i].fala_ok[t] = 0;
    }
}

/* Para a fala que está tocando */
static void pers_para(void) {
    if (pers_falando >= 0)
        for (int t = 0; t < PERS_NFALAS; t++)
            if (pers[pers_falando].fala_ok[t]) StopSound(pers[pers_falando].fala[t]);
    pers_falando = -1;
    est_voz_fim = 0;
}

/* Personagem p fala (interrompe quem estava falando). rotulo: o que aparece no balão (pode ser NULL). */
static void pers_fala(int p, int tipo, const char *rotulo) {
    if (p < 0 || p >= PERS_N || tipo < 0 || tipo >= PERS_NFALAS) return;
    pers_para();
    snprintf(pers_fala_rotulo, sizeof pers_fala_rotulo, "%s", rotulo ? rotulo : "");
    pers_falando = p;
    pers_fala_tipo = tipo;
    pers_fala_ini = GetTime();
    pers_fala_dur = 1.5; /* sem áudio: o balão fica 1,5 s */
    if (pers[p].fala_ok[tipo]) {
        Sound s = pers[p].fala[tipo];
        pers_fala_dur = (double)s.frameCount / (double)(s.stream.sampleRate > 0 ? s.stream.sampleRate : 44100);
        PlaySound(s);
    }
    est_voz_fim = pers_fala_ini + pers_fala_dur + 0.15; /* a música de fundo abaixa enquanto alguém fala */
}

/* Id do personagem que está falando neste momento (ou -1) */
static int pers_falando_agora(void) {
    if (pers_falando >= 0 && GetTime() < pers_fala_ini + pers_fala_dur) return pers_falando;
    return -1;
}

/* Sorteia quem fala de forma aleatória nesta rodada: 0, 1 ou 2 jogadas (nunca mais que 2 falas) */
static void pers_planeja_rodada(void) {
    int r = rand() % 100;
    int k = (r < PERS_CHANCE_0) ? 0 : (r < PERS_CHANCE_0 + PERS_CHANCE_1 ? 1 : 2);
    for (int i = 0; i < 4; i++) pers_plano[i] = 0;
    while (k > 0) {
        int s = rand() % 4;
        if (!pers_plano[s]) { pers_plano[s] = 1; k--; }
    }
}

/* Chamar quando o jogador da jogada 'ordem' (0..3 na rodada) joga uma carta */
static void pers_jogou(int ordem, int p) {
    if (ordem < 0 || ordem > 3 || !pers_plano[ordem]) return;
    pers_plano[ordem] = 0;
    if (pers_falando_agora() >= 0) return; /* não corta quem já está falando */
    pers_fala(p, PERS_FRASE, NULL);
}

/* Escolhe, entre os 2 jogadores de uma dupla, quem fala a resposta (aceitar / correr / aumentar) */
static int pers_sorteia_da_dupla(tp_fila *f, int dupla) {
    tp_fila c = *f;
    tp_jogador j;
    int achados[2], n = 0;
    while (!filaVazia(&c) && n < 2) {
        removeFila(&c, &j);
        if (j.dupla == dupla) achados[n++] = j.personagem;
    }
    if (n == 0) return -1;
    return achados[rand() % n];
}

#endif
