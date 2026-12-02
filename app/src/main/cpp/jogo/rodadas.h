/*======================= BIBLIOTECA DE DETERMINAÇÃO DA RODADA =======================*/
#ifndef rodadas_h
#define rodadas_h

#include <stdio.h>
#include <string.h>

#include "tipos.h"
#include "pilha.h"
#include "fila.h"
#include "baralho.h"
#include "jogador.h"
#include "truco.h"
#include "var.h"
#include "mural.h"
#include "arvoreavl.h"
#include "caderneta.h"
#include "ui.h"

int forcaValor (int numero){
    //Retorna a força da carta baseada no índice do vetor referencia
    int referencia[10] = {4,5,6,7,11,12,13,14,2,3};
    
    for (int i=0; i<10; i++){
        if (numero == referencia[i])
            return i;
    }
    
    return -1; //Em caso de erro (se o valor da carta não for nenhum dos valores válidos), retorna -1
}

int forcaNaipe (char naipe){
    //Retorna a força da carta baseada em seu naipe, seguindo: O < E < C < P
    switch (naipe) {
        case 'O': 
            return 1;  // O = Ouros
        case 'E': 
            return 2;  // E = Espadas
        case 'C': 
            return 3;  // C = Copas
        case 'P': 
            return 4;  // P = Paus
        default:
            return 0; //Em caso de erro (se o naipe da carta não for nenhum dos naipes válidos), retorna 0
    }
}

int comparaForca (carta a, carta b, carta manilha){
    //Compara a força de 2 cartas, considerando a manilha
    // 1: carta A é a mais forte  |  -1: carta B é a mais forte  |  0: empate
    
    int aManilha=0, bManilha=0;  //Booleanos que verificam se cartas são manilha
    
    if (a.numero == manilha.numero)
        aManilha = 1;
    if (b.numero == manilha.numero)
        bManilha = 1;
    
    //Casos em que 1 das cartas é manilha:
    if (aManilha && !bManilha)
        return 1;
        
    else if (!aManilha && bManilha)
        return -1;
    
    //Caso as 2 são manilhas:
    if (aManilha && bManilha){
        int Forca= forcaNaipe(a.naipe)-forcaNaipe(b.naipe);
        
        if (Forca<0)
            return -1;
        else if (Forca>0)
            return 1;
        else
            return 0;
    }
    
    //Caso as 2 tenham o mesmo número, compara os naipes:
    if (a.numero == b.numero){
        int Forca= forcaNaipe(a.naipe)-forcaNaipe(b.naipe);
        
        if (Forca<0)
            return -1;
        else if (Forca>0)
            return 1;
        else
            return 0;
    }
    //Caso contrário, compara os seus números:
    else{
        int Forca= forcaValor(a.numero)-forcaValor(b.numero);
        
        if (Forca<0)
            return -1;
        else if (Forca>0)
            return 1;
        else
            return 0;
    }
}

void insertionSort (carta_jogada mesa[4], carta manilha){
    //Ordena por força crescente das 4 cartas jogadas na mesa, considerando a manilha
    //POR QUE INSERTION SORT? Para um vetor pequeno (tamanho 4), esse algoritmo é de fácil implementação e com funcionamento análogo ao ordenamento real de cartas
    for (int i = 1; i < 4; i++) {
        carta_jogada chave = mesa[i];
        int j = i - 1;
        
        while (j >= 0 && comparaForca(chave.cartaJogada, mesa[j].cartaJogada, manilha) < 0) {
            mesa[j + 1] = mesa[j];
            j--;
        }
        
        mesa[j + 1] = chave;
    }
}

int resultadoRodada (carta_jogada mesa[4], carta manilha) {
    //Determina a dupla vencedora da rodada (1 ou 2, ou 0 em caso de empate)
    
    carta_jogada ordenadas[4];
    for (int i = 0; i < 4; i++)
        ordenadas[i] = mesa[i]; //Faz uma cópia da mesa para não alterar sua ordem original
    
    insertionSort(ordenadas, manilha); //Ordeno as cartas da mesa da menor para maior força
    
    int duplaVencedora = ordenadas[3].dupla; //Pego a dupla da última carta (a mais forte)
    
    //Verifico se há cartas empatadas com a vencedora:
    for (int i = 2; i >= 0; i--) {
        if (comparaForca(ordenadas[i].cartaJogada, ordenadas[3].cartaJogada,manilha) != 0)
            break;
            
        if (ordenadas[i].dupla != duplaVencedora) //Se as cartas mais fortes forem de duplas diferentes e de mesma força:
            return 0;
    }
    
    return duplaVencedora;
}

int resultadoMao (int resultados[3], int duplaMao) {
    //Determina a dupla vencedora da rodada (1 ou 2) por meio do vetor que armazena os resultados das rodadas
    int rod1 = resultados[0];
    int rod2 = resultados[1];
    int rod3 = resultados[2];
    
    //Caso 1: primeira rodada empatada
    if (rod1 == 0){
        //se a segunda não empatar, ela é a decisiva:
        if(rod2 != 0)
            return rod2;
        
        //Se a segunda empatar, a terceira será a decisiva:
        if(rod3 != 0)
            return rod3;
        
        return duplaMao; //Em caso de 3 empates, a primeira dupla a jogar é a vencedora
    }
    
    if (rod2 == 0) //Se a segunda rodada empatar, a primeira é decisiva:
        return rod1;
    
    if (rod1 == rod2) //Se uma dupla vencer as 2 primeiras:
        return rod1;
    
    if (rod3 != 0) //Se a terceira rodada for a decisiva:
        return rod3;
    
    return rod1; //Se a terceira empatar e essa é a rodada decisiva, a primeira dupla a ganhar 1 rodada vence
}


int executaRodada(tp_fila *Jogadores, carta *vira, carta *manilha, tp_truco *trucoAtual, int placar[], tp_listad *listaVAR, int maoAtual, int numRodada, ArvAVL *Caderneta,tp_pilha* baralho) {
    //Função que executa uma rodada completa, permitindo que os quatro jogadores joguem uma carta e, em seguida, determina qual dupla é vencedor, salvando no VAR
    carta_jogada mesa[4];

    strcpy(trucoAtual->quemTrucou.nome, ""); //inicializa as informacoes sobre pedidos de truco
    trucoAtual->quemRetrucou= -1;


    //Limpa a mesa antes de começar (caso alguém corra antes dos 4 jogarem)
    for (int i = 0; i < 4; i++) {
        mesa[i].cartaJogada.numero = 0;
        mesa[i].cartaJogada.naipe = ' ';
        strcpy(mesa[i].jogador, "Nao jogou");
        mesa[i].dupla = 0;
    }

    g_ui.mesa = mesa; //a interface desenha as cartas que estão na mesa
    g_ui.rodada = numRodada;

    int perderamroubando = 0; 

    pers_planeja_rodada(); //sorteia (de 0 a 2) quem vai soltar uma frase aleatória nesta rodada

    //Loop para os 4 jogadores jogarem na mesa
    for (int i = 0; i < 4; i++) {
        if (trucoAtual->maoEncerrada != -1) {
            break; //Se alguém correr do truco, interrompe a rodada
        }
        tp_jogador quemJoga;
        topoFila(Jogadores, &quemJoga);
        perderamroubando=vezJogador(Jogadores, mesa, vira, i, trucoAtual, placar, Caderneta, baralho);
        if (perderamroubando == 0 && trucoAtual->maoEncerrada == -1)
            pers_jogou(i, quemJoga.personagem); //jogou a carta: talvez o personagem fale
        if(perderamroubando!=0){
            trucoAtual->maoEncerrada=perderamroubando;
            break; //Se alguem foi pego roubando, interrompe a rodada
        }
    }

    int vencedor = 0;
    int alguem_correu = 0;

    //Verifica se a rodada foi até o fim ou se alguém correu
     if (trucoAtual->maoEncerrada == -1) {
        vencedor = resultadoRodada(mesa, *manilha); //Usa a sua função com Insertion Sort!
        alguem_correu = 0;
        g_ui.destaqueDupla = vencedor; //as cartas da dupla vencedora ficam com a borda dourada
        g_ui.esconderMao = 1;
        if (vencedor == 0) ui_aviso("A rodada %d empatou (cangou)!", numRodada);
        else ui_aviso("A dupla %d venceu a rodada %d!", vencedor, numRodada);
        g_ui.destaqueDupla = 0;
        g_ui.esconderMao = 0;
    } else if(perderamroubando!=0){
        vencedor=perderamroubando;
        alguem_correu=0;
        pontuaMao(placar, vencedor, trucoAtual->valormao); //CORREÇÃO: quem pegou o ladrão ganha os pontos da mão (antes o placar não mudava)
        ui_msg("Pegos roubando! A dupla %d leva a mão!", vencedor);
    }else{
        alguem_correu = 1;
        // Se maoEncerrada guardou quem correu ou quem ganhou, garantimos a dupla vencedora
        vencedor = trucoAtual->duplapediu;
        ui_msg("Correram do truco! A dupla %d leva a mão!", vencedor);
    }

    //O VAR: Salva tudo que rolou nesta rodada dentro da lista
    salvar_rodada(listaVAR, maoAtual, numRodada, mesa, vencedor, trucoAtual->quemTrucou, trucoAtual->quemRetrucou, alguem_correu);

    g_ui.mesa = NULL; //a mesa local deixa de existir ao sair da função
    return vencedor;
}

void registrarDuplaVencedora(tp_fila Jogadores, int duplaVencedora){
    //Função que envia a dupla vencedora para o mural
    tp_jogador atual;

    for (int i = 0; i < nJogadores; i++) {
        removeFila(&Jogadores, &atual); //Percorro a fila de jogadores
        
        if (atual.dupla == duplaVencedora) { //Descubro os nomes dos integrantes da dupla vencedora
            registrarMaoGanha(atual.nome);
        }
    }
}

void anunciaMao(int dupla, int mao, int pontos, int placar[]) {
    //Avisa na tela qual dupla ganhou a mão e como ficou o placar
    g_ui.esconderMao = 0;
    ui_aviso("A dupla %d venceu a mão %d e ganhou %d ponto(s)!\nPlacar: Dupla 1 [%d] x [%d] Dupla 2", dupla, mao, pontos, placar[0], placar[1]);
}

void realizar_mao(tp_fila *Jogadores, int placar[], tp_listad *listaVAR, int maoAtual, ArvAVL *Caderneta, int *valorDaMao){
    //Função que executa as 3 rodadas de uma mão, determina a dupla vencedora e atualiza quem será a próxima mão.
    //Devolve em valorDaMao quantos pontos a mão valeu (usado para descobrir a "mão mais cara" da partida).
    tp_pilha baralho;
    inicializapilha(&baralho);
    randomizador(&baralho);

    carta vira, manilha;
    vira_manilha(&baralho, &manilha, &vira);
    distribui_cartas(&baralho, Jogadores);

    tp_jogador jogInicial;
    topoFila(Jogadores, &jogInicial); //salva o jogador que inicia a mao, evitando ordem equivocada na proxima mao caso algum jogador corra de um truco

    tp_truco trucoAtual;
    trucoAtual.valormao = 1;
    trucoAtual.duplapediu = 0;
    trucoAtual.esperandoAceitar = false;
    trucoAtual.maoEncerrada = -1;

    int resultados[3] = {-1, -1, -1};
    int duplaMao = qualDuplaAtual(Jogadores); //Dupla que inicia a mão

    //Entrega à interface tudo o que a mesa precisa desenhar nesta mão:
    g_ui.ativo = 1;
    g_ui.placar = placar;
    g_ui.fila = Jogadores;
    g_ui.vira = &vira;
    g_ui.manilha = &manilha;
    g_ui.valorMao = &trucoAtual.valormao;
    g_ui.mao = maoAtual;
    g_ui.rodada = 1;
    g_ui.mesa = NULL;
    g_ui.esconderMao = 0;
    g_ui.destaqueDupla = 0;
    g_ui.mesaQuebrada = 0; //a mesa volta inteira a cada mão
    g_ui.animando = 0;
    g_ui.cartaSolta = -1;
    ui_limpa_log();
    ui_msg("Mão %d começou. Boa sorte!", maoAtual);

    for (int r = 0; r < 3; r++) {
        resultados[r] = executaRodada(Jogadores, &vira, &manilha, &trucoAtual, placar, listaVAR, maoAtual, r + 1, Caderneta, &baralho);

        //Se alguém correu no truco (ou foi pego roubando), a mão acaba imediatamente
        if (trucoAtual.maoEncerrada != -1)
            break;

        //Verifica se a mão já foi decidida na 2ª rodada (ex: Dupla 1 ganhou as duas primeiras, ou empatou uma e ganhou outra)
        if (r == 1) {
            if ((resultados[0] == resultados[1] && resultados[0] != 0) ||
                (resultados[0] == 0 && resultados[1] != 0) ||
                (resultados[1] == 0 && resultados[0] != 0)) {
                break; // Não precisa jogar a 3ª rodada!
            }
        }
    }

    int duplaVencedoraMao;
    if (trucoAtual.maoEncerrada != -1) {
        //Os pontos já foram somados ao placar (por correTruco ou por executaRodada, no caso de roubo)
        duplaVencedoraMao = trucoAtual.maoEncerrada;
    } else {
        //Calcula quem levou a mão pelas 3 rodadas e atualiza o placar
        duplaVencedoraMao = resultadoMao(resultados, duplaMao);
        placar[duplaVencedoraMao - 1] += trucoAtual.valormao;
    }
    registrarDuplaVencedora(*Jogadores, duplaVencedoraMao);
    atualizaMaosGanhas(Caderneta, Jogadores, duplaVencedoraMao);
    *valorDaMao = trucoAtual.valormao;
    anunciaMao(duplaVencedoraMao, maoAtual, trucoAtual.valormao, placar);

    atualizaOrdem(Jogadores, jogInicial);//atualiza a ordem dos jogadores para a proxima mao

    //Variáveis locais vão sumir: a interface não pode mais apontar para elas
    g_ui.vira = NULL;
    g_ui.manilha = NULL;
    g_ui.valorMao = NULL;
    g_ui.mesa = NULL;
}

int determinaMaoMaisCara(int valoresMao[], int quantidade) {
    //Função que retorna a POSIÇÃO (índice) da mão que valeu mais pontos na partida (-1 se nenhuma mão foi jogada)
    int pos = -1, maior = 0;

    for (int i = 0; i < quantidade; i++) { //Percorro o vetor com os valores das mãos, guardando onde está o maior
        if (valoresMao[i] > maior) {
            maior = valoresMao[i];
            pos = i;
        }
    }

    return pos;
}

#endif