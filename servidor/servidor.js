/* Servidor de salas do Truco online.
 *
 * Node puro, sem nenhuma biblioteca de fora (nada de "npm install"), para rodar de graça em
 * qualquer lugar: Render, Fly.io, Railway, ou no seu próprio PC com "node servidor.js".
 *
 * Ele NÃO conhece as regras do truco. Cada aparelho roda o jogo inteiro por conta própria e o
 * servidor só faz duas coisas:
 *   1. juntar 4 pessoas numa sala com um código de 4 letras;
 *   2. repassar as jogadas para todo mundo SEMPRE NA MESMA ORDEM.
 * Como os 4 jogos começam com a mesma semente de embaralhamento e recebem as mesmas jogadas na
 * mesma ordem, eles chegam exatamente no mesmo resultado. É o que se chama de "passo travado".
 *
 * Mensagens (texto puro, campos separados por |):
 *   do jogador:  criar|CODIGO|senha|nome|personagem
 *                entrar|CODIGO|senha|nome|personagem
 *                pers|n                       (trocou de personagem na sala de espera)
 *                comecar|semente              (só o dono da sala)
 *                a|tipo|v1|v2                 (uma jogada)
 *                ping
 *   do servidor: sala|CODIGO|lugar
 *                lobby|quantos|nome,pers|nome,pers|...
 *                comecar|semente|nome,pers|nome,pers|nome,pers|nome,pers
 *                a|lugar|tipo|v1|v2
 *                saiu|lugar|nome
 *                erro|mensagem
 *                pong
 */
'use strict';
const http = require('http');
const crypto = require('crypto');

const PORTA = process.env.PORT || 8787;
const LUGARES = 4;
const SALA_PARADA_MS = 30 * 60 * 1000;   // sala sem ninguém falando por 30 min é apagada
const LETRAS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // sem I, O, 0 e 1 (confundem na hora de digitar)

const salas = new Map();
const conectados = new Set();   // todo mundo que está com a conexão aberta

function novoCodigo() {
  let c;
  do {
    c = '';
    for (let i = 0; i < 4; i++) c += LETRAS[crypto.randomInt(LETRAS.length)];
  } while (salas.has(c));
  return c;
}

function limpa(txt, max) {
  return String(txt || '').replace(/[|\r\n]/g, ' ').trim().slice(0, max);
}

/* ------------------------------------------------------------------ *
 *  WebSocket na unha (RFC 6455), só o que o jogo usa: texto, ping/pong *
 * ------------------------------------------------------------------ */
function aperto(req, socket) {
  const chave = req.headers['sec-websocket-key'];
  if (!chave) { socket.destroy(); return false; }
  const aceite = crypto.createHash('sha1')
    .update(chave + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11')
    .digest('base64');
  socket.write(
    'HTTP/1.1 101 Switching Protocols\r\n' +
    'Upgrade: websocket\r\n' +
    'Connection: Upgrade\r\n' +
    'Sec-WebSocket-Accept: ' + aceite + '\r\n\r\n');
  socket.setNoDelay(true);
  return true;
}

function quadro(texto, codOp = 0x1) {
  const corpo = Buffer.from(texto, 'utf8');
  const n = corpo.length;
  let cab;
  if (n < 126) {
    cab = Buffer.alloc(2);
    cab[1] = n;
  } else if (n < 65536) {
    cab = Buffer.alloc(4);
    cab[1] = 126;
    cab.writeUInt16BE(n, 2);
  } else {
    cab = Buffer.alloc(10);
    cab[1] = 127;
    cab.writeUInt32BE(0, 2);
    cab.writeUInt32BE(n, 6);
  }
  cab[0] = 0x80 | codOp;
  return Buffer.concat([cab, corpo]);
}

/* Vai juntando os bytes que chegam e devolve as mensagens completas. */
function leitor(aoReceber, aoFechar, aoPing) {
  let buf = Buffer.alloc(0);
  let pedacos = [];         // partes de uma mensagem quebrada em vários quadros
  return (parte) => {
    buf = Buffer.concat([buf, parte]);
    for (;;) {
      if (buf.length < 2) return;
      const fim = (buf[0] & 0x80) !== 0, op = buf[0] & 0x0f;
      const temMascara = (buf[1] & 0x80) !== 0;
      let n = buf[1] & 0x7f, p = 2;
      if (n === 126) { if (buf.length < 4) return; n = buf.readUInt16BE(2); p = 4; }
      else if (n === 127) {
        if (buf.length < 10) return;
        const alto = buf.readUInt32BE(2);
        if (alto !== 0) { aoFechar(); return; }       // mensagem gigante: não é coisa do jogo
        n = buf.readUInt32BE(6); p = 10;
      }
      if (n > 1 << 20) { aoFechar(); return; }
      if (temMascara && buf.length < p + 4) return;
      const mascara = temMascara ? buf.slice(p, p + 4) : null;
      if (temMascara) p += 4;
      if (buf.length < p + n) return;
      const dados = Buffer.from(buf.slice(p, p + n));
      if (mascara) for (let i = 0; i < n; i++) dados[i] ^= mascara[i & 3];
      buf = buf.slice(p + n);

      if (op === 0x8) { aoFechar(); return; }         // o outro lado pediu para fechar
      if (op === 0x9) { aoPing(dados); continue; }    // ping
      if (op === 0xa) continue;                       // pong
      if (op === 0x0 || op === 0x1) {
        pedacos.push(dados);
        if (fim) {
          const texto = Buffer.concat(pedacos).toString('utf8');
          pedacos = [];
          for (const linha of texto.split('\n')) if (linha.trim()) aoReceber(linha.trim());
        }
      } else {
        pedacos = [];                                 // binário: o jogo não manda nada disso
      }
    }
  };
}

/* ------------------------------------------------------------------ *
 *                              As salas                               *
 * ------------------------------------------------------------------ */
function manda(jog, texto) {
  if (!jog || jog.socket.destroyed) return;
  try { jog.socket.write(jog.cru ? texto + '\n' : quadro(texto)); } catch (e) { /* caiu, o close trata */ }
}

function mandaTodos(sala, texto) {
  for (const j of sala.jogadores) if (j) manda(j, texto);
}

function textoLobby(sala) {
  const partes = [];
  for (let i = 0; i < LUGARES; i++) {
    const j = sala.jogadores[i];
    partes.push(j ? j.nome + ',' + j.pers : ',-1');
  }
  return 'lobby|' + sala.jogadores.filter(Boolean).length + '|' + partes.join('|');
}

function entra(sala, jog) {
  let lugar = -1;
  for (let i = 0; i < LUGARES; i++) if (!sala.jogadores[i]) { lugar = i; break; }
  if (lugar < 0) return -1;
  sala.jogadores[lugar] = jog;
  jog.sala = sala;
  jog.lugar = lugar;
  return lugar;
}

function sai(jog) {
  const sala = jog.sala;
  if (!sala) return;
  jog.sala = null;
  if (sala.jogadores[jog.lugar] !== jog) return;
  sala.jogadores[jog.lugar] = null;
  if (sala.jogadores.every((j) => !j)) { salas.delete(sala.codigo); return; }
  // Durante a partida a saída de qualquer um encerra o jogo para os outros.
  mandaTodos(sala, 'saiu|' + jog.lugar + '|' + jog.nome);
  if (!sala.comecou) mandaTodos(sala, textoLobby(sala));
}

function trata(jog, linha) {
  const c = linha.split('|');
  const cmd = c[0];

  if (cmd === 'ping') { manda(jog, 'pong'); return; }

  if (cmd === 'criar') {
    if (jog.sala) return manda(jog, 'erro|Você já está em uma sala');
    const cod = limpa(c[1], 8).toUpperCase().replace(/[^A-Z0-9]/g, '');
    if (cod.length < 3) return manda(jog, 'erro|Nome de sala inválido (3 a 8 letras ou números).');
    if (salas.has(cod)) return manda(jog, 'erro|Já existe uma sala com esse nome. Escolha outro.');
    const sala = { codigo: cod, senha: limpa(c[2], 8), jogadores: new Array(LUGARES).fill(null), comecou: false, visto: Date.now() };
    salas.set(sala.codigo, sala);
    jog.nome = limpa(c[3], 20) || 'Jogador';
    jog.pers = parseInt(c[4], 10);
    if (!Number.isInteger(jog.pers)) jog.pers = -1;
    entra(sala, jog);
    manda(jog, 'sala|' + sala.codigo + '|0');
    mandaTodos(sala, textoLobby(sala));
    return;
  }

  if (cmd === 'entrar') {
    if (jog.sala) return manda(jog, 'erro|Você já está em uma sala');
    const sala = salas.get(limpa(c[1], 8).toUpperCase());
    if (!sala) return manda(jog, 'erro|Sala não encontrada. Confira o código.');
    if (sala.comecou) return manda(jog, 'erro|Essa partida já começou.');
    if ((sala.senha || '') !== limpa(c[2], 8)) return manda(jog, 'erro|Senha incorreta.');
    jog.nome = limpa(c[3], 20) || 'Jogador';
    jog.pers = parseInt(c[4], 10);
    if (!Number.isInteger(jog.pers)) jog.pers = -1;
    const lugar = entra(sala, jog);
    if (lugar < 0) return manda(jog, 'erro|Essa sala já está cheia.');
    manda(jog, 'sala|' + sala.codigo + '|' + lugar);
    mandaTodos(sala, textoLobby(sala));
    return;
  }

  const sala = jog.sala;
  if (!sala) return;
  sala.visto = Date.now();

  if (cmd === 'pers' && !sala.comecou) {
    const p = parseInt(c[1], 10);
    jog.pers = Number.isInteger(p) ? p : -1;
    mandaTodos(sala, textoLobby(sala));
    return;
  }

  if (cmd === 'comecar') {
    if (jog.lugar !== 0) return;                                  // só o dono da sala começa
    if (sala.jogadores.filter(Boolean).length < LUGARES) return manda(jog, 'erro|Faltam jogadores.');
    if (sala.comecou) return;
    sala.comecou = true;
    let semente = parseInt(c[1], 10);
    if (!Number.isInteger(semente) || semente <= 0) semente = crypto.randomInt(1, 2000000000);
    const quem = sala.jogadores.map((j) => j.nome + ',' + j.pers).join('|');
    mandaTodos(sala, 'comecar|' + semente + '|' + quem);
    return;
  }

  if (cmd === 'a') {
    // Repassa para TODOS, inclusive para quem mandou: assim os 4 jogos aplicam as jogadas
    // exatamente na mesma ordem, que é quem garante que ninguém dessincroniza.
    const tipo = parseInt(c[1], 10) | 0, v1 = parseInt(c[2], 10) | 0, v2 = parseInt(c[3], 10) | 0;
    mandaTodos(sala, 'a|' + jog.lugar + '|' + tipo + '|' + v1 + '|' + v2);
    return;
  }
}

/* ------------------------------------------------------------------ *
 *                          HTTP + WebSocket                           *
 * ------------------------------------------------------------------ */
const servidor = http.createServer((req, res) => {
  // Página simples: serve para o Render ver que está vivo e para você conferir no navegador.
  res.writeHead(200, { 'Content-Type': 'text/plain; charset=utf-8' });
  res.end('Servidor do Truco no ar.\nSalas abertas: ' + salas.size + '\n');
});

servidor.on('upgrade', (req, socket) => {
  if (!aperto(req, socket)) return;
  const jog = { socket, sala: null, lugar: -1, nome: 'Jogador', pers: -1, visto: Date.now() };
  conectados.add(jog);
  const fechar = () => { sai(jog); conectados.delete(jog); try { socket.destroy(); } catch (e) {} };
  const aoReceber = leitor(
    (linha) => { try { trata(jog, linha); } catch (e) { console.error('erro ao tratar:', e.message); } },
    fechar,
    (dados) => { try { socket.write(quadro(dados.toString('binary'), 0xa)); } catch (e) {} }
  );
  socket.on('data', (d) => { jog.visto = Date.now(); aoReceber(d); });
  // Depois do upgrade o socket fica meio-aberto quando o outro lado manda FIN: sem tratar o
  // 'end' a saída do jogador passaria despercebida e a sala ficaria com um lugar fantasma.
  socket.on('end', fechar);
  socket.on('close', fechar);
  socket.on('error', fechar);
});

/* Quem perdeu o sinal (celular na mão, aba fechada no susto) não manda FIN nenhum:
 * sem isso o lugar ficaria preso na sala para sempre. */
setInterval(() => {
  const agora = Date.now();
  for (const jog of conectados) {
    if (agora - jog.visto > 120000) { sai(jog); conectados.delete(jog); try { jog.socket.destroy(); } catch (e) {} }
    else if (agora - jog.visto > 30000) { try { jog.socket.write(quadro('', 0x9)); } catch (e) {} }
  }
}, 15000).unref();

// Faxina: sala esquecida some sozinha.
setInterval(() => {
  const agora = Date.now();
  for (const [cod, sala] of salas)
    if (agora - sala.visto > SALA_PARADA_MS && sala.jogadores.every((j) => !j)) salas.delete(cod);
}, 60 * 1000).unref();

servidor.listen(PORTA, () => console.log('Truco: servidor de salas na porta ' + PORTA));

/* Porta extra em TCP cru (uma mensagem por linha), ligada só quando TCP_TESTE está definida.
 * Serve para os testes automáticos do jogo, que rodam fora do navegador e não falam WebSocket.
 * Em produção essa variável não existe, então nada disso sobe. */
if (process.env.TCP_TESTE) {
  require('net').createServer((sock) => {
    const jog = { socket: sock, sala: null, lugar: -1, nome: 'Jogador', pers: -1, visto: Date.now(), cru: true };
    let resto = '';
    sock.setNoDelay(true);
    sock.on('data', (d) => {
      resto += d.toString('utf8');
      let i;
      while ((i = resto.indexOf('\n')) >= 0) {
        const linha = resto.slice(0, i).trim();
        resto = resto.slice(i + 1);
        if (linha) { try { trata(jog, linha); } catch (e) { console.error(e.message); } }
      }
    });
    const fim = () => { sai(jog); try { sock.destroy(); } catch (e) {} };
    sock.on('end', fim); sock.on('close', fim); sock.on('error', fim);
  }).listen(+process.env.TCP_TESTE, () => console.log('Truco: porta de teste TCP ' + process.env.TCP_TESTE));
}
