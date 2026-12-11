@echo off
REM MIX AURA AT 03 - instalador VST3 (execute como Administrador)
setlocal
set "SRC=%~dp0VST3\MIX AURA AT 03.vst3"
set "DST=%CommonProgramFiles%\VST3"

net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Clique com o botao direito em INSTALAR.bat e escolha "Executar como administrador".
  pause
  exit /b 1
)

if not exist "%SRC%" (
  echo Plugin nao encontrado em: "%SRC%"
  pause
  exit /b 1
)

if not exist "%DST%" mkdir "%DST%"
if exist "%DST%\MIX AURA AT 03.vst3" rmdir /s /q "%DST%\MIX AURA AT 03.vst3"
xcopy "%SRC%" "%DST%\MIX AURA AT 03.vst3\" /E /I /Y >nul

echo.
echo Instalado em: %DST%\MIX AURA AT 03.vst3
echo No FL Studio: Options ^> Manage plugins ^> Find plugins.
pause
