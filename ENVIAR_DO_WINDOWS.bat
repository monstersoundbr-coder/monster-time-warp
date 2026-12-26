@echo off
setlocal EnableExtensions EnableDelayedExpansion
title MONSTER TIME WARP - Gerar instalador de Mac na nuvem
cd /d "%~dp0"
echo ============================================================
echo   MONSTER TIME WARP - gerar o instalador de Mac pelo Windows
echo ============================================================
echo.
if not exist "%~dp0COMPILAR_MAC.command" (
    echo [ERRO] Extraia o zip inteiro antes de abrir este arquivo.
    goto erro
)
where git >nul 2>nul
if errorlevel 1 (
    echo [ERRO] Instale o Git em https://git-scm.com e rode de novo.
    goto erro
)
set "USUARIO=monstersoundbr-coder"
set /p "USUARIO=Usuario do GitHub (Enter = monstersoundbr-coder): "
set "USUARIO=!USUARIO: =!"
set "REPO=https://github.com/!USUARIO!/monster-time-warp"
echo Conferindo o repositorio. Se abrir uma janela do GitHub, faca o login nela.
git ls-remote "!REPO!.git" >nul 2>nul
if errorlevel 1 (
    echo.
    echo O repositorio ainda nao existe. Na pagina que vai abrir, clique em "Create repository".
    start "" "https://github.com/new?name=monster-time-warp&visibility=private"
    pause
)
if not exist ".git" git init
if errorlevel 1 goto erro
git config user.name "Monster Sound BR"
git config user.email "!USUARIO!@users.noreply.github.com"
git add -A
git update-index --chmod=+x COMPILAR_MAC.command Mac/scripts/postinstall
git commit -m "Monster Time Warp para Mac"
git branch -M main
git remote remove origin >nul 2>nul
git remote add origin "!REPO!.git"
echo.
echo Enviando a versao nova no lugar da antiga...
git push -u --force origin main
if errorlevel 1 goto erro
echo.
echo ============================================================
echo   ENVIADO! O Mac da nuvem ja esta compilando.
echo   Na pagina que vai abrir, clique em "Monster Time Warp para Mac".
echo   Quando ficar verde, baixe "Monster-Time-Warp-Mac" em Artifacts.
echo ============================================================
start "" "!REPO!/actions"
echo.
pause
exit /b 0
:erro
echo.
echo ===== DEU ERRO: tire foto da tela e mande no chat =====
pause
exit /b 1
