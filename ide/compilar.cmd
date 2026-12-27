@echo off
rem Arma build\MISIRI.exe con el compilador de C# que ya trae Windows. No hay que instalar nada.
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
set RECURSOS=
for %%f in (sw\arranque.S sw\enlace.ld sw\misiri.c sw\misiri.h) do call set RECURSOS=%%RECURSOS%% /resource:%%f,sw/%%~nxf
for %%f in (sw\programas\*.c sw\programas\*.S) do call set RECURSOS=%%RECURSOS%% /resource:%%f,ejemplos/%%~nxf
for %%f in (sw\dibujos\*.txt) do call set RECURSOS=%%RECURSOS%% /resource:%%f,dibujos/%%~nxf
for %%f in (sw\hex\*.hex) do call set RECURSOS=%%RECURSOS%% /resource:%%f,hex/%%~nxf
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 ^
  /win32icon:ide\misiri.ico /out:build\MISIRI.exe /r:System.Numerics.dll %RECURSOS% /resource:scripts\vivado\placa.tcl,placa.tcl ide\*.cs || exit /b 1
echo Listo: build\MISIRI.exe
