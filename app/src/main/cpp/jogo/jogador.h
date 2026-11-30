/*======================= BIBLIOTECA DE CADASTRO DOS JOGADORES =======================*/
#ifndef jogador_h
#define jogador_h
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "tipos.h"
#include "pilha.h"
#include "fila.h"
#include "baralho.h"
#include "truco.h"
#include "arvoreavl.h"
#include "caderneta.h"
#include "ui.h"
#define nCartas 3
#define nJogadores 4

//Criando e cadastrando os 4 jogadores na função void (cujo parâmetro é vetor - passagem por referência), já separando-os em duplas:


void organizaJogadores(ArvAVL *Caderneta, tp_fila *Jogadores) {
    //Lendo e armazenando dados numa fila de jogadores:
    /*OBJETIVO: a fila possibilita que os jogadores sejam organizados em um array que segue uma ordem de chegada,
    fazendo com que a roda de jogo seja respeitada do início ao fim */

    for (int i = 0; i < nJogadores; i++) {
        tp_jogador jog_aux;
        jog_aux.personagem = -1;
        perguntaNomeJogador(Caderneta, jog_aux.nome, i+1,*Jogadores, &jog_aux.personagem); //essa funcao garante que um nome ja existente na caderneta seja utilizado novamente sem o usario saber que ele ja esta na caderneta, evitando cadastros erroneos

        //Separando as duplas de acordo com o valor de i:
        if (i % 2 == 0)
            jog_aux.dupla = 1;

        else
            jog_aux.dupla = 2;

        insereFila(Jogadores, jog_aux);
    }

    atualizaPartidasJogadas(Caderneta, Jogadores); //adiciona um ao numero de partidas jogadas de cada jogador na caderneta
}

void inicializaMao (int *maoAtual){
	//Inicializa a mão atual para as próximas operações
	*maoAtual = -1;
}

int defineMaoSeguinte(int* maoAtual) {
    //Determinando a próxima "mão" do jogo, mudando quem é a mão (parâmetro é ponteiro de inteiro, com passagem por referência para atualizar o valor da mão atual)
    int maoProx = ((*maoAtual) + 1) % nJogadores; //o trecho "% nJogadores" garante que a maoProx sempre será um valor entre 0 e 3, sem acessar um 'jogador' inexistente

    *maoAtual = maoProx;
    return (*maoAtual);
}

int qualDuplaAtual(tp_fila *Jogadores){
    //Função que retorna a dupla a qual o jogador atual pertence:
    tp_jogador atual;
    topoFila(Jogadores, &atual); //Descubro o jogador da vez
    return atual.dupla; //Retorno sua dupla
}

int escolheuJogar(tp_fila *Jogadores, carta_jogada mesa[4], int numJogadorAtual, int indice){
    //Função que permite que o primeiro jogador da fila escolha uma carta da própria mão e coloque-a na mesa (vez do jogador):
    //Retorna 1 se a carta foi jogada || 0 se o jogador cancelou a escolha
    carta_jogada cartaEscolhida;
    if (!qual_carta_jogar(Jogadores, &cartaEscolhida, indice)) //Jogador seleciona a carta a ser jogada
        return 0;
    mesa[numJogadorAtual]=cartaEscolhida; //Coloca a carta selecionada pelo jogador na mesa
    return 1;
}


int skill_check() {
    //Teste de reflexo do "tentar a sorte": aperte ESPAÇO só quando aparecer ">>> AGORA! <<<" (a tela está em ui.h)
    //Retorna 1 se o jogador acertou, 0 se falhou
    return ui_skill_check();
}


int tentar_a_sorte(tp_fila* Jogadores, tp_pilha* baralho) {

    //Função que pergunta qual carta o jogador deseja trocar, e atualiza a mão do jogador
    //Retorna 1 se deu certo (ou se o jogador cancelou) || 0 se o jogador foi pego roubando
    tp_jogador aux, atual;
    topoFila(Jogadores, &atual); //seleciona o jogador do topo
    char nome[60], titulo[120];
    est_capitaliza(atual.nome, nome, sizeof nome);
    snprintf(titulo, sizeof titulo, "%s, qual carta você quer trocar?", nome);

    int j = ui_escolha_carta(titulo, 1); //0..cartasRestantes-1, ou -1 se cancelar
    if (j < 0 || j >= atual.cartasRestantes) { //Cancelou: volta para o menu de ações
        return 1;
    }

    if (skill_check() == 0) {
        return 0;
    }

    if(alturapilha(*baralho)<=25){
        ui_aviso("Perceberam que quase metade do baralho desapareceu!");
        return 0;
    }

	carta novaCarta;
	pop(baralho, &novaCarta); //Pega a nova carta do baralho

    removeFila(Jogadores,&atual);
	atual.mao[j] = novaCarta; //Atualiza a carta escolhida na mão do jogador
    insereFila(Jogadores,atual);

    for (int i = 0; i < nJogadores - 1; i++) {
        removeFila(Jogadores, &aux);
        insereFila(Jogadores, aux);
    }

    return 1;
}

void escolheuRoubar(tp_fila* jogadores, tp_pilha* baralho,int* repete) {
    //Função que permite que o primeiro jogador da fila escolha uma carta para tentar a sorte trocando-a com outra carta aleatória
    *repete=tentar_a_sorte(jogadores, baralho);
}


int vezJogador(tp_fila *Jogadores, carta_jogada mesa[4], carta *vira, int numJogadorAtual, tp_truco *trucoAtual, int placar[], ArvAVL *Caderneta, tp_pilha* baralho){
    //Função que controla o que acontece durante a vez de cada jogador:
    //Retorna 0 se a vez terminou normalmente || o número da dupla que ganha a mão se o jogador foi pego roubando

    //Fica no laço até o jogador efetivamente jogar uma carta (ou a mão acabar): pedir truco ou cancelar uma escolha volta ao menu
    for (;;) {
        int repete=0;
        int duplaAtual=qualDuplaAtual(Jogadores);
        int truco_possivel=podeTruco(trucoAtual, duplaAtual);

        char rotuloTruco[40];
        snprintf(rotuloTruco, sizeof rotuloTruco, "%s!", truco_possivel ? ui_nome_aposta(proximoValor(trucoAtual->valormao)) : "TRUCO");
        for (char *p = rotuloTruco; *p; p++) *p = (char)toupper((unsigned char)*p);

        //O jogador arrasta uma carta até a mesa (1), clica em TRUCO (2) ou em ROUBAR (3)
        int indice = -1;
        int acao = ui_turno(truco_possivel, rotuloTruco, &indice);
        if (acao == UI_ACAO_ROUBAR) acao = 3;

        if (acao == 1) {
            if (escolheuJogar(Jogadores, mesa, numJogadorAtual, indice))
                return 0; //jogou a carta: a vez acabou
        }
        else if (acao == 2) {
            pedeTruco(trucoAtual, duplaAtual, placar, *Jogadores, Caderneta);
            if (trucoAtual->maoEncerrada != -1) //se a mão foi encerrada (alguém correu), não há mais o que jogar
                return 0;
            //se a mão não foi encerrada, o jogador ainda deve jogar, dando continuidade à partida
        }
        else { // Se o jogador escolher roubar ativa a função para roubar
            escolheuRoubar(Jogadores,baralho,&repete);
            if (repete == 0) { //Caso tenha falhado roubando, a dupla perde a rodada
                ui_aviso("Você foi descoberto roubando!!");
                return (duplaAtual == 1) ? 2 : 1; // Retorna a dupla oposta
            }
            //Caso ele consiga roubar (ou cancele), o jogo segue
        }
    }
}

void atualizaOrdem(tp_fila *Jogadores, tp_jogador jogInicial){
    tp_jogador aux;
    topoFila(Jogadores, &aux);
    while(strcmp(aux.nome, jogInicial.nome)!=0){
        prox_jogador(Jogadores); //anda a fila de jogadores ate que o jogador que iniciou a mao fique em primeiro de novo
        topoFila(Jogadores, &aux);
    }
    prox_jogador(Jogadores); //anda uma posicao para que na proxima mao o jogador depois do jogador que iniciou a mao passe a iniciar
}


#endif
