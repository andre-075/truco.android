# Gerar o APK sem Android Studio (GitHub Actions)

O GitHub compila o jogo para você, de graça, e entrega o `app-debug.apk` pronto.

## 1. Preparar (uma vez)
1. Crie uma conta em **github.com** (grátis).
2. Instale o **Git para Windows**: git-scm.com/download/win (Next, Next, Finish).
3. No GitHub, clique em **+ > New repository**. Nome: `truco`. Marque **Private** (ou Public) e clique **Create repository**. Não marque README.

## 2. Enviar a pasta
Abra o PowerShell **dentro da pasta `truco_android`** (a que tem o `settings.gradle`) e rode, um de cada vez
(troque `SEU_USUARIO` pelo seu usuário do GitHub):
```
git init
git add .
git commit -m "Truco Android"
git branch -M main
git remote add origin https://github.com/SEU_USUARIO/truco.git
git push -u origin main
```
- Na primeira vez o Git pede para entrar na conta do GitHub (abre o navegador). Faça o login.
- Se o Git reclamar de "user.name/email": `git config --global user.name "Seu Nome"` e
  `git config --global user.email "seu@email.com"`, e repita o `git commit`.
- O envio tem uns 90 MB e demora um pouco.

## 3. Baixar o APK
1. No repositório, abra a aba **Actions**. O "Gerar APK do Truco" começa sozinho (leva ~10 a 20 min na primeira vez).
   Se não começou: clique nele > **Run workflow**.
2. Quando ficar com ✅ verde, clique na execução e role até **Artifacts**.
3. Baixe **Truco-APK** (um zip). Dentro dele está o `app-debug.apk`.

## 4. Instalar no celular
Mande o `app-debug.apk` para o celular (Drive/cabo), abra e permita "instalar apps desconhecidos" quando o Android pedir.

## Se der ❌ vermelho
Abra a execução, clique no passo que falhou, copie as últimas linhas do erro e mande para o Claude corrigir.
Depois de corrigir os arquivos, é só repetir: `git add .`, `git commit -m "ajuste"`, `git push` — o GitHub compila de novo.
