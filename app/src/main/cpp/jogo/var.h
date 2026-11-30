/*======================= BIBLIOTECA DO VAR (HISTÓRICO DUPLAMENTE ENCADEADO) =======================*/
#ifndef var_h
#define var_h

#include <stdio.h>
#include <string.h>
#include "tipos.h"
#include "listade.h"

void salvar_rodada(tp_listad *listaVAR, int mao, int numRodada, carta_jogada mesa[4], int vencedor, tp_jogador quemTrucou, int quemRetrucou, int corre) {
    tp_salvar item;
    item.mao = mao;
    item.numRodada = numRodada;
    for (int i = 0; i < 4; i++) {
        item.cartas[i] = mesa[i];
    }
    item.vencedor = vencedor;
    item.quemTrucou = quemTrucou;     // Guarda apenas quem fez o ULTIMO pedido (3, 6 ou 12)
    item.quemRetrucou = quemRetrucou; // Guarda apenas quem aceitou ou correu desse ultimo pedido
    item.corre = corre;

    insere_listad_no_fim(listaVAR, item);
}

//OBS: a exibição do VAR (rodada a rodada, anterior/próxima) agora é a tela ui_var(), em ui.h

#endif