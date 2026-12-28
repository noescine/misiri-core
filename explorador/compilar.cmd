@echo off
rem Arma build\MISIRI_explorador.exe con el compilador de C# que ya trae Windows. No hay que instalar nada.
rem Los datos del chip, chip.dat, no van en el repo: estan en la pagina de versiones, o los hace empacar.py con lo que deja chip.yml.
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
if "%~1"=="" (set DATOS=build\chip.dat) else (set DATOS=%~1)
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /nowarn:649 /codepage:65001 ^
  /win32icon:ide\misiri.ico /out:build\MISIRI_explorador.exe /resource:%DATOS%,chip.dat ide\Tema.cs explorador\*.cs || exit /b 1
echo Listo: build\MISIRI_explorador.exe
