@echo off
setlocal
cd /d "%~dp0"

set "DATA=%CD%\data"
set "CONF=%DATA%\coolcoin.conf"
set "CLI=%CD%\bin\coolcoin-cli.exe"

if exist "%CLI%" (
  "%CLI%" -datadir="%DATA%" -conf="%CONF%" stop
)


echo CoolWallet stopped.
endlocal
