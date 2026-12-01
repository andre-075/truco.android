# Truco - Bar do Pato (versão raylib)

## Como compilar
Precisa da raylib instalada (https://www.raylib.com). Na pasta do projeto:

- **Windows (MinGW / w64devkit do instalador da raylib):**
  `gcc main.c -o truco.exe -lraylib -lopengl32 -lgdi32 -lwinmm`  (ou `mingw32-make`)
- **Linux:** `gcc main.c -o truco -lraylib -lGL -lm -lpthread -ldl -lrt -lX11`  (ou `make`)

Rode o executável **na pasta do projeto** (ou deixe-o ao lado das pastas `musicas`, `fundos`, `imagens` e `fonts`).
`mural.txt` e `caderneta.txt` são criados/atualizados nessa mesma pasta.

## Pastas
| pasta | conteúdo |
|---|---|
| `musicas/` | as músicas (.mp3/.ogg/.wav). Qualquer arquivo colocado aqui entra na playlist aleatória. Use nomes sem acento. |
| `fundos/`  | imagens de fundo do jogo (.png/.jpg). Uma é sorteada a cada partida. |
| `imagens/bar_do_pato.png` | fundo da tela inicial |
| `imagens/mao_a.png`, `mao_b.png` | mãos que batem na mesa |
| `imagens/skillcheck.png` | disco do teste de reflexo do ROUBAR |
| `personagens/<nome>/` | ícone, foto na cadeira e as 5 falas de cada personagem (.ogg) |
| `imagens/mesa*.png` | a mesa branca e suas duas metades (animação de quebra) |
| `fonts/`   | fonte DejaVu (acentos e negrito) |
| `creditos/` | o vídeo dos créditos: `video.dat` (os quadros) e `som.ogg` (a trilha) |

## Arquivos do código
- `estetica.h` - **biblioteca estética**: música (aleatória, `est_mutar_musica`, `est_passar_musica`), fundos, fonte, botões, cartas.
- `creditos.h` - tela de **Créditos**: toca o vídeo da pasta `creditos/`.
- `ui.h` - telas: menu inicial, "O que é Truco?", mesa, VAR, mural, caderneta, fim de partida.
- `main.c`, `rodadas.h`, `jogador.h`, `truco.h`, `baralho.h`, `caderneta.h`, `mural.h`, `var.h`, ... - lógica do jogo (a mesma de antes, trocando `printf/scanf` por chamadas de `ui.h`).

## Controles
- **Sua vez:** arraste uma carta da sua mão até a mesa e solte. Botão **TRUCO!** (vira SEIS!/DOZE!) no canto inferior direito, com **ROUBAR** logo acima. Atalho: tecla **T** pede truco.
- **Tela cheia:** tecla **F11** ou o botão "Tela cheia" no canto superior direito (volta com o mesmo botão/tecla). O jogo se ajusta ao tamanho da tela mantendo a proporção; a janela também pode ser redimensionada.
- Quando alguém **aceita** um truco, uma mão (um punho desenhado ou uma das duas mãos de foto, sorteada) desce do alto da tela e bate na mesa e ela quebra no meio; o jogo segue "em tela cheia", com o fundo bem mais à mostra (a mesa volta inteira na próxima mão).
- **ESC durante a partida** abre o menu de pausa: continuar, mutar/passar música ou **sair para a página inicial**. Na tela inicial o ESC não faz nada.
- Outros botões e cartas: mouse. Teclas 1-3 também escolhem botões. **ROUBAR** é um teste de reflexo: uma agulha gira no disco e você aperta **ESPAÇO** (ou clica) quando ela passar pela zona amarela. A velocidade varia (moderada ou rápida); errar = pego roubando.
- Música: botões **Mutar** e **Próxima** no canto superior direito de qualquer tela.
- **ESC não fecha o jogo.** Para sair: botão **Sair do jogo** na tela inicial (o X da janela também funciona).
- **Mural:** clique no nome de um jogador para selecioná-lo e use **Remover selecionado**; **Limpar mural** apaga todos os registros (os dois pedem confirmação). No código: `removerFregues`, `removerDoMural` e `limparMural` em `mural.h`.
- **Personagens:** ao digitar o nome, escolha um personagem pelos ícones (ele fala a frase de efeito; cada personagem só pode ser de um jogador). Na partida ele senta num canto da mesa (parceiros em cantos opostos) e fala: ao pedir truco (3), ao aumentar para 6/12 (re truco), ao aceitar, ao correr e em frases aleatórias ao jogar uma carta (por rodada: 58% nenhuma, 30% uma, 12% duas, nunca mais que 2). A música de fundo abaixa enquanto alguém fala. Para trocar os áudios, substitua os .ogg da pasta do personagem (precisam ser Ogg Vorbis).

## Ícone do .exe
`icone.ico` / `icone.rc` / `imagens/icone.png` (a logo do Truco). A janela já usa o ícone sozinha. Para o **arquivo .exe** também mostrar o ícone no Windows:
```
C:\msys64\ucrt64\bin\windres.exe icone.rc -O coff -o icone.o
C:\msys64\ucrt64\bin\gcc.exe main.c icone.o -o truco.exe -mwindows -lraylib -lglfw3 -lopengl32 -lgdi32 -lwinmm
```
(`-mwindows` tira a janela preta do terminal.)

## Jeito fácil no Windows
De dois cliques em `COMPILAR.bat`: ele compila (com ícone e sem janela preta) e copia as DLLs. Depois é só abrir `truco.exe`.
Para mandar a um amigo, zipe a pasta inteira (sem `mural.txt` e `caderneta.txt`).

Personagens novos: **Malévola** (`personagens/malevola`), **Hatsune Miku** (`personagens/hatsune`) e
**Soussa** (`personagens/soussa`). Cada um tem as 5 falas em Ogg Vorbis, como os outros.

## Créditos (vídeo)
Botão **Créditos** na tela inicial, logo abaixo de "Caderneta". Ele toca o vídeo em tela cheia e volta
ao menu sozinho no fim; **ESC** sai antes da hora. A música do bar fica parada durante o vídeo e volta
depois, e os botões de música somem (reaparecem se o mouse subir até o canto superior direito).

A raylib não toca vídeo, então o MP4 virou dois arquivos dentro de `creditos/`:

| arquivo | o que é |
|---|---|
| `video.dat` | todos os quadros em JPEG (960x540, 24 por segundo) dentro de um arquivo só, com um índice no começo |
| `som.ogg`   | a trilha sonora do vídeo (Ogg Vorbis) |

Quem manda no tempo é o som: a cada frame o jogo vê em que segundo o áudio está e mostra o quadro
daquele instante, então a imagem nunca descola do som (num PC lento ele só pula quadros).

Para trocar o vídeo, gere os dois arquivos de novo a partir de um MP4 (precisa do ffmpeg e do Python):

```
ffmpeg -i video.mp4 -vf "fps=24,scale=960:540:flags=lanczos" -q:v 7 q/%05d.jpg
ffmpeg -i video.mp4 -vn -ac 2 -ar 44100 -c:a libvorbis -q:a 4 creditos/som.ogg
python monta_video.py          # junta a pasta q/ em creditos/video.dat
```

Formato do `video.dat` (inteiros de 4 bytes, little-endian):
`"TRVD" | versão | largura | altura | fps*1000 | n | deslocamento[n+1] | os n JPEGs`.

## Código secreto
Na tela de cadastro (nome/personagem), aperte **↑ ↑ ↓ ↓** no teclado: o cadastro é pulado nos 4 jogadores
(nomes `jogador1`..`jogador4`, personagens sorteados e diferentes). Só funciona com teclado (PC).

## Tela em pé (retrato)
O jogo é desenhado em 1280x720 (deitado) ou 720x1280 (em pé) e o layout muda sozinho:
em pé, os painéis vão para o topo, a mesa fica no meio, as cartas embaixo e os botões ROUBAR/TRUCO
lado a lado na base. No PC dá para ver isso esticando a janela para ficar mais alta do que larga.


## Truco online (só no navegador)

A versão web tem o botão **Jogar online**: quatro pessoas, cada uma no seu aparelho. Um cria a
sala, os outros três entram com o código de 4 letras, e o dono começa a partida.

| arquivo | o que faz |
|---|---|
| `rede.h` | conversa com o servidor (WebSocket) e sorteia as cartas igual em todos os aparelhos |
| `ui_online.h` | telas de criar/entrar na sala, sala de espera e a partida em rede |
| `servidor/servidor.js` | o servidor de salas (fica no repositório do APK, não é preciso para o .exe) |

### Como funciona: passo travado
O servidor **não conhece as regras do truco**. Os quatro aparelhos rodam o jogo inteiro, cada um
por si, e duas coisas garantem que todos vejam a mesma partida:

1. os quatro embaralham com a **mesma semente** (`rede_rand`, um xorshift32 nosso: `rand()` não
   serve porque muda de sistema para sistema);
2. **toda jogada passa pelo servidor**, que devolve a mesma sequência para os quatro — inclusive
   para quem jogou, que espera a própria jogada voltar antes de aplicá-la.

Diferenças de relógio não atrapalham: se um celular demora mais para fechar um aviso, ele só chega
um pouquinho depois no mesmo ponto. O que precisa bater é a **ordem** das jogadas, não a hora.

Os ganchos de rede ficam dentro do `ui.h`, nas funções que esperam o jogador: `ui_turno`,
`ui_escolha`, `ui_escolha_carta`, `ui_skill_check` e `ui_aviso` (este, no online, fecha sozinho —
ninguém pode ficar esperando os outros três clicarem em OK). Cada aparelho desenha só as próprias
cartas e gira a mesa para o dono ficar na cadeira de baixo.

Uma consequência honesta: como cada aparelho roda o jogo inteiro, as cartas dos outros existem na
memória dele (a tela nunca mostra). Entre amigos está de bom tamanho; valendo dinheiro, não.

### Endereço do servidor
Fica em `web/shell.html`, na linha `window.TRUCO_SERVIDOR`. Para testar outro sem recompilar, basta
pôr `?servidor=ws://...` no fim do link.

### Atalho novo
Durante o seu turno, as teclas **1, 2 e 3** jogam a carta sem precisar arrastar (vale offline também).
