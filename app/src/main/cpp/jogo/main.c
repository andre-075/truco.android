/*======================= CÓDIGO MAIN DO JOGO =======================*/
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include "raylib.h"
#include "tipos.h"
#include "pilha.h"
#include "fila.h"
#include "listade.h"
#include "estetica.h"   // música, fundos, fontes, botões e cartas
#include "personagens.h" // personagens: ícones, fotos e falas
#include "ui.h"         // telas: menu, mesa, VAR, mural, caderneta...
#include "creditos.h"   // tela de créditos: toca o vídeo da pasta creditos/
#include "baralho.h"
#include "truco.h"
#include "jogador.h"
#include "var.h"
#include "rodadas.h"
#include "caderneta.h"
#include "ui_online.h" // truco online: salas e partida em rede (só no navegador)

/* Joga UMA partida (até uma dupla chegar a 12 pontos), mostra o VAR e o mural no final
 * e devolve 1 se os jogadores querem jogar de novo ou 0 se querem voltar ao menu. */
static tp_listad *g_listaVAR_atual = NULL; // VAR da partida em andamento (para liberar se saírem pelo menu do ESC)

static int partida(ArvAVL *CADERNETA, tp_fila *JOGADORES) {
    est_usar_fundo(EST_FUNDO_JOGO); // dentro do jogo o fundo é uma das imagens sorteadas

    // Inicializando a lista duplamente encadeada do VAR:
    tp_listad *listaVAR = inicializa_listad();
    g_listaVAR_atual = listaVAR;

    int MAOatual;
    //inicializando a mão atual:
    inicializaMao(&MAOatual);

    int placar[2];
    inicializaPlacar(placar); // Zera a pontuação

    int valoresMao[MAX_MAOS]; // valoresMao[i] = quantos pontos valeu a mão de posição i
    int duplasMao[MAX_MAOS];  // duplasMao[i]  = qual dupla (1 ou 2) ganhou essa mão
    int totalMaos = 0;        // quantas mãos já foram jogadas (e a próxima posição livre dos vetores)

    g_ui.fila = JOGADORES;
    g_ui.placar = placar;

    // Loop principal da partida até alguma dupla atingir a pontuação de vitória
    while (vencedorPartida(placar) == 0) {
        MAOatual++; // inicializaMao deixa em -1: na primeira mão vira 0, e a mão exibida é MAOatual + 1 = 1
        int valorDaMao = 1;

        int antes[2] = {placar[0], placar[1]}; // placar antes da mão, para saber quanto ela valeu e quem ganhou

        // Executa a mão (até 3 rodadas) e já salva cada rodada no listaVAR
        realizar_mao(JOGADORES, placar, listaVAR, MAOatual + 1, CADERNETA, &valorDaMao);

        if (totalMaos < MAX_MAOS) { // guarda a mão para o mural (quanto valeu e quem ganhou)
            int ganhos = (placar[0] - antes[0]) + (placar[1] - antes[1]); // só uma dupla pontua por mão
            valoresMao[totalMaos] = ganhos > 0 ? ganhos : valorDaMao;
            duplasMao[totalMaos] = (placar[0] > antes[0]) ? 1 : 2;
            totalMaos++;
        }
    }

    // Mão mais cara da partida: qual foi, quanto valeu e que dupla a ganhou (determinaMaoMaisCara em rodadas.h)
    tp_mao_cara maoCara = {0, 0, 0};
    int pos = determinaMaoMaisCara(valoresMao, totalMaos);
    if (pos >= 0) {
        maoCara.numero = pos + 1; // as posições começam em 0, mas as mãos são numeradas a partir de 1
        maoCara.valor = valoresMao[pos];
        maoCara.dupla = duplasMao[pos];
    }

    // Fim da partida: troca o fundo, mostra o VAR e o mural (veja ui_pos_partida em ui.h)
    int resposta = ui_pos_partida(vencedorPartida(placar), placar, listaVAR, CADERNETA, maoCara);

    g_ui.placar = NULL; // 'placar' é local desta função
    g_ui.fila = NULL;
    libera_listad(listaVAR);
    g_listaVAR_atual = NULL;

    return (resposta == UI_POS_REVANCHE);
}

/* Cadastra os 4 jogadores e joga partidas enquanto eles quiserem a revanche */
static void jogar(ArvAVL *CADERNETA) {
    tp_fila JOGADORES;
    inicializaFila(&JOGADORES);
    ui_reset_jogo();

    // ESC durante o cadastro (nome/personagem) volta para a página inicial; ESC durante a partida
    // abre o menu de pausa e "Sair para a página inicial" também cai aqui:
    if (UI_SETJMP(ui_voltar_menu) != 0) {
        ui_voltar_armado = 0;
        est_em_esc = 0; // o longjmp saiu de dentro do tratamento do ESC
        if (g_listaVAR_atual) { libera_listad(g_listaVAR_atual); g_listaVAR_atual = NULL; }
        ui_reset_jogo();
        est_usar_fundo(EST_FUNDO_INICIO);
        return;
    }

    ui_voltar_armado = 2; // fase de cadastro: ESC cancela e volta ao menu
    // Cadastrando os jogadores (cada um já entra na caderneta):
    organizaJogadores(CADERNETA, &JOGADORES);
    cadastrarJogadoresMural(&JOGADORES); // garante que os 4 apareçam no mural
    ui_define_assentos(&JOGADORES);      // cada jogador senta em volta da mesa (parceiros de frente um para o outro)
    ui_voltar_armado = 1;

    int revanche;
    do {
        revanche = partida(CADERNETA, &JOGADORES);
        if (revanche)
            atualizaPartidasJogadas(CADERNETA, &JOGADORES); // a revanche conta como mais uma partida
    } while (revanche);

    ui_voltar_armado = 0;
    ui_reset_jogo();
}

int main(void) {
    /*__________ Inicializando o Jogo __________*/
    // A semente de randomização do código
    srand(time(NULL));

    // As pastas "musicas", "fundos", "imagens" e "fonts" ficam junto do executável.
    // Se o jogo foi aberto de outra pasta, vai para a pasta do executável.
#if !defined(TRUCO_ANDROID) && !defined(TRUCO_WEB)
    if (!DirectoryExists("fundos") || !DirectoryExists("musicas"))
        ChangeDirectory(GetApplicationDirectory());
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
#elif defined(TRUCO_WEB)
    SetConfigFlags(FLAG_WINDOW_RESIZABLE); // navegador: a tela acompanha a janela
#else
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT); // celular: tela cheia sempre, os arquivos ficam dentro do APK
#endif
#ifdef TRUCO_ANDROID
    InitWindow(0, 0, "Truco - Bar do Pato"); // 0,0 = tamanho real da tela (necessário para o jogo girar)
#else
    InitWindow(EST_LARGURA, EST_ALTURA, "Truco - Bar do Pato");
#endif
#if !defined(TRUCO_ANDROID) && !defined(TRUCO_WEB)
    { Image ic = LoadImage("imagens/icone.png"); // ícone da janela e da barra de tarefas
      if (ic.data) { SetWindowIcon(ic); UnloadImage(ic); } }
#endif
    SetExitKey(KEY_NULL); // O ESC NÃO fecha o jogo: para sair existe o botão "Sair do jogo" na tela inicial
#ifndef TRUCO_WEB
    SetTargetFPS(60); // no navegador o ritmo vem do WindowShouldClose (emscripten_sleep)
#endif

    est_iniciar(); // fontes, música aleatória tocando e fundos
    pers_iniciar(); // ícones, fotos e vozes dos personagens
    est_esc_hook = ui_esc_jogo; // ESC abre o menu de pausa durante a partida
    ui_reset_jogo();

    // Iniciaalizando a arvoreAVL da caderneta
    ArvAVL* CADERNETA;
    CADERNETA=criarAVL();
    carregarCaderneta(CADERNETA);

    int sair = 0;
    while (!sair) {
        ui_pular_cadastro = 0; // o código secreto (partida sem registro) só vale até voltar ao menu
        switch (ui_menu_principal()) {
            case UI_MENU_JOGAR:     jogar(CADERNETA);                 break;
            case UI_MENU_COMO:      ui_como_jogar();                  break;
            case UI_MENU_MURAL:     ui_mural(NULL, NULL, "Voltar");   break;
            case UI_MENU_CADERNETA: ui_caderneta(CADERNETA);          break;
            case UI_MENU_CREDITOS:  ui_creditos();                    break;
#ifdef TRUCO_REDE
            case UI_MENU_ONLINE:    jogar_online(CADERNETA);          break;
#endif
            case UI_MENU_SAIR:      sair = 1;                         break;
        }
    }

    liberaABB(CADERNETA);
    pers_finalizar();
    est_finalizar();
    CloseWindow();
    return 0;
}
