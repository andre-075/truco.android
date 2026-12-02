/*======================= BIBLIOTECA DE DETERMINAÇÃO DA CADERNETA =======================*/
#ifndef caderneta_h
#define caderneta_h

#include <stdio.h>
#include <string.h>
#include "tipos.h"
#include "plataforma.h"
#include "arvoreavl.h"
#include "fila.h"
#include <ctype.h>
#include "ui.h"

#define arquivoCaderneta est_dados("caderneta.txt")

void carregarCaderneta(ArvAVL *Caderneta){
    FILE *arquivo= fopen(arquivoCaderneta, "r"); //abre o arquivo e le os dados existentes

    if(arquivo==NULL){ //se nao tiver conseguido abrir o arquivo
        return;
    }

    tp_caderneta aux;

    while(fscanf(arquivo, " %49[^\t]\t%d\t%d\t%d\t%d", aux.nome, &aux.partidasJogadas, &aux.maosGanhas, &aux.trucosPedidos, &aux.quantasCorridas)==5){ 
        //a condicional significa que foi possivel acessar as 5 informacoes referentes a caderneta
        inserir(Caderneta, aux.nome);//insere o jogador salva na arvore, remontando a com as informacoes salvas

        struct NO *noAtual;
        noAtual=retornaNO(Caderneta, aux.nome); //busca a pessoa que esta sendo reinserida na arvore a fim de colocar suas informacoes novamenta

        if(noAtual!=NULL){
            noAtual->info = aux; // restaura as informacoes salvas no disco(aux) para o no da arvore que esta sendo remontada
        }
    }

    fclose(arquivo);
}

void salvarCaderneta(ArvAVL *Caderneta){
    if (ui_pular_cadastro) return; //código secreto: partida sem registro, não grava nada
    FILE *arquivo= fopen(arquivoCaderneta, "w"); //abre o arquivo e le os dados existentes

    if(arquivo==NULL){ //se nao tiver conseguido abrir o arquivo
        ui_msg("Erro ao salvar a caderneta!");
        return;
    }

    percorretd(Caderneta, arquivo); //percorre todos os nos da arvore/ caderneta, salvando-os no disco

    fclose(arquivo);
    est_dados_salvos(); //navegador: guarda no armazenamento do navegador
}

//OBS: a consulta à caderneta (busca por nome + lista completa) agora é a tela ui_caderneta(), em ui.h

int jogadorNaPartida(tp_fila Jogadores,char Nome[]){
    if(filaVazia(&Jogadores)){
        return 0;
    }
    while(!filaVazia(&Jogadores)){
        tp_jogador aux;
        removeFila(&Jogadores,&aux);
        if(strcmp(aux.nome,Nome)==0){
            return 1;
        }
    }
    return 0;
}

void perguntaNomeJogador(ArvAVL *Caderneta, char Nome[], int num,tp_fila Jogadores, int *personagem){ //essa funcao serve para verificar se esse nome ja existe na caderneta, evitando que novos jogadores escolham nomes iguais e que salvem suas informcaoes de forma inadequada
    char titulo[40], dica[200];
    snprintf(titulo, sizeof titulo, "Jogador %d", num);
    snprintf(dica, sizeof dica, "Insira o nome do jogador %d. Ele joga na Dupla %d (os jogadores 1 e 3 formam a Dupla 1; o 2 e o 4, a Dupla 2).", num, (num % 2 == 1) ? 1 : 2);

    //personagens que os jogadores anteriores já escolheram (cada personagem só pode ser de um jogador)
    char ocupados[PERS_N];
    memset(ocupados, 0, sizeof ocupados);
    tp_fila copiaJ = Jogadores;
    while (!filaVazia(&copiaJ)) {
        tp_jogador outro;
        removeFila(&copiaJ, &outro);
        if (outro.personagem >= 0 && outro.personagem < PERS_N) ocupados[outro.personagem] = 1;
    }
    *personagem = -1;

    for (;;) { //repete a pergunta ate que um nome valido seja escolhido
        if (!ui_pular_cadastro) ui_nome_personagem(titulo, dica, Nome, 40, personagem, ocupados);
        if (ui_pular_cadastro) { //código secreto (cima cima baixo baixo): pula o cadastro com nome e personagem automáticos
            snprintf(Nome, 40, "jogador%d", num);
            int livres[PERS_N], nl = 0;
            for (int i = 0; i < PERS_N; i++) if (!ocupados[i]) livres[nl++] = i;
            *personagem = nl > 0 ? livres[rand() % nl] : 0;
            break; //sem registro: o nome temporário NÃO entra na caderneta
        }
        for (int i = 0; Nome[i] != '\0'; i++) {
            Nome[i] = tolower((unsigned char)Nome[i]);
        }
        if(jogadorNaPartida(Jogadores,Nome)){
            ui_aviso("Esse jogador já está na partida!\nEscolha outro nome.");

        }else if(consultarValorAVL(Caderneta, Nome)){ //o nome ja foi cadastrado
            char bonito[60], pergunta[160];
            est_capitaliza(Nome, bonito, sizeof bonito);
            snprintf(pergunta, sizeof pergunta, "Esse nome já está cadastrado! Você é %s?", bonito);
            const char *ops[2] = {"Sou eu", "Escolher outro nome"};
            if (ui_escolha(pergunta, ops, 2) == 0) //0: "Sou eu"
                break;
        }else{ //nome nao cadastrado
            ui_aviso("Novo no Bar do Pato! Bem-vindo!!");
            inserir(Caderneta, Nome); //insere o nome caso ele ainda nao exista na caderneta
            break;
        }
    }
    //observacao: caso o nome ja exista e a pessoa confirme que é ela, a insercao nao ocorre

    salvarCaderneta(Caderneta); //salva as alteracoes no disco
}
//observacao: perguntaNomeJogador tambem insere o nome valido na arvore/caderneta

void atualizaPartidasJogadas(ArvAVL *Caderneta, tp_fila *Jogadores){
    for(int i=0; i<nJogadores; i++){ //loop para percorrer todos os jogadores da partida atual
        tp_jogador JogAtual;
        topoFila(Jogadores, &JogAtual); //acessa o jogador na fila
        struct NO* cadernetaAtual;
        cadernetaAtual=retornaNO(Caderneta, JogAtual.nome); //busca o jogador atual na caderneta, retornando um ponteiro para seu no
        if(cadernetaAtual!=NULL){
            (cadernetaAtual->info.partidasJogadas)++; //adiciona um nas partidas jogadas
        }
        prox_jogador(Jogadores); //anda a fila, permitindo que a funcao passe pelos outros jogadores
    }
    salvarCaderneta(Caderneta); //salva as alteracoes no disco
}

void atualizaMaosGanhas(ArvAVL *Caderneta, tp_fila *Jogadores, int duplaVenc){
    for(int i=0; i<nJogadores; i++){ //loop para percorrer todos os jogadores da partida atual
        tp_jogador JogAtual;
        topoFila(Jogadores, &JogAtual);
        if(JogAtual.dupla==duplaVenc){ //verifica se o jogador atual é da dupla vencedora, caso contrario, nao adiciona nada no contador de maos ganhas
            struct NO* cadernetaAtual;
            cadernetaAtual=retornaNO(Caderneta, JogAtual.nome); //busca o jogador atual na caderneta, retornando um ponteiro para seu no
            if(cadernetaAtual!=NULL){
                (cadernetaAtual->info.maosGanhas)++;//adiciona um nas maos ganhas
            }
        }
        prox_jogador(Jogadores); //anda a fila, permitindo que a funcao passe pelos outros jogadores
    }
    salvarCaderneta(Caderneta); //salva as alteracoes no disco
}

void atualizaTrucoPedido(ArvAVL *Caderneta, char Nome[]){ //o nome é a pessoa que pediu o truco
    struct NO* cadernetaAtual;
    cadernetaAtual=retornaNO(Caderneta, Nome); //busca a pessoa que pediu o truco na caderneta, retornando um ponteiro para o no na caderneta
    if(cadernetaAtual!=NULL){
        cadernetaAtual->info.trucosPedidos++; //incrementa um no truco pedido
    }
    salvarCaderneta(Caderneta); //salva as alteracoes no disco
}
//obs: essa funcao é chamada dentro de pedetruco, entao, adiciona ao contador apenas da pessoa que inicia o pedido de truco

void atualizaCorridas(ArvAVL *Caderneta, char Jog1[], char Jog2[]){
    struct NO *cader1, *cader2;
    cader1=retornaNO(Caderneta, Jog1); //ponteiro do no do primeiro jogador da dupla
    cader2=retornaNO(Caderneta, Jog2); //ponteiro do no do segundo jogador da dupla

    if(cader1 != NULL){
        cader1->info.quantasCorridas++;
    }

    if(cader2 != NULL){
        cader2->info.quantasCorridas++;
    }
    salvarCaderneta(Caderneta); //salva as alteracoes no disco
}
#endif