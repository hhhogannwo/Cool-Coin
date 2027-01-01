@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "ROOT=%CD%"
set "DATA=%ROOT%\data"
set "CONF=%DATA%\coolcoin.conf"
set "DAEMON=%ROOT%\bin\coolcoind.exe"
set "CLI=%ROOT%\bin\coolcoin-cli.exe"
set "GUI=%ROOT%\CoolWallet.exe"
if not exist "%DAEMON%" goto FAILED
if not exist "%CLI%" goto FAILED
if not exist "%GUI%" goto FAILED
if not exist "%CONF%" goto FAILED

"%CLI%" -datadir="%DATA%" -conf="%CONF%" getblockchaininfo >nul 2>&1
if not errorlevel 1 goto RPC_READY
echo Starting Cool Coin daemon...
start "" /b "%DAEMON%" -datadir="%DATA%" -conf="%CONF%" -server=1 -listen=1
set /a COUNT=0
:WAIT_RPC
timeout /t 2 /nobreak >nul
"%CLI%" -datadir="%DATA%" -conf="%CONF%" getblockchaininfo >nul 2>&1
if not errorlevel 1 goto RPC_READY
set /a COUNT+=1
if %COUNT% GEQ 45 goto FAILED
goto WAIT_RPC

:RPC_READY
"%CLI%" -datadir="%DATA%" -conf="%CONF%" getnetworkinfo | findstr /c:"270304" >nul
if errorlevel 1 goto OLD_NODE
"%CLI%" -datadir="%DATA%" -conf="%CONF%" -rpcwallet=coolwallet getwalletinfo >nul 2>&1
if not errorlevel 1 goto OPEN_GUI
"%CLI%" -datadir="%DATA%" -conf="%CONF%" loadwallet coolwallet >nul 2>&1
if not errorlevel 1 goto OPEN_GUI
rem Never replace an existing wallet that failed to load.
if exist "%DATA%\wallets\coolwallet" goto FAILED
if exist "%DATA%\coolwallet" goto FAILED
"%CLI%" -datadir="%DATA%" -conf="%CONF%" listwalletdir | findstr /i /c:"coolwallet" >nul
if not errorlevel 1 goto FAILED
"%CLI%" -datadir="%DATA%" -conf="%CONF%" createwallet coolwallet
if errorlevel 1 goto FAILED
:OPEN_GUI
set "COOLCOIN_CLI=%CLI%"
set "COOLCOIN_DATADIR=%DATA%"
set "COOLCOIN_CONF=%CONF%"
set "COOLCOIN_WALLET=coolwallet"
start "" "%GUI%"
exit /b 0
:OLD_NODE
echo An older Cool Coin node is still running. Open the old CoolWallet folder,
echo run STOP-COOLWALLET.bat there, wait one minute, then start this version again.
pause
exit /b 1
:FAILED
echo ERROR: Wallet could not start. Confirm the correct node, configuration and wallet. No existing wallet was replaced.
pause
exit /b 1
