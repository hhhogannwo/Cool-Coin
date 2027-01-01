$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = (Resolve-Path "$PSScriptRoot/..").Path
$temp = Join-Path $env:RUNNER_TEMP ("CoolWallet v27.3.4 Windows " + [Guid]::NewGuid())
New-Item -ItemType Directory -Path $temp | Out-Null
$node = $null
$gui = $null
$oldPath = $env:PATH
try {
    $zip = "$root/dist/CoolWallet-Windows-x86_64.zip"
    $expected = ((Get-Content "$root/dist/SHA256SUMS-Windows.txt" -TotalCount 1) -split '\s+')[0]
    if ((Get-FileHash -Algorithm SHA256 $zip).Hash -ne $expected) { throw 'Package SHA256 mismatch' }
    Expand-Archive -Path $zip -DestinationPath $temp
    $app = Join-Path $temp 'CoolWallet-Windows-x86_64'
    $cli = Join-Path $app 'bin/coolcoin-cli.exe'
    $data = Join-Path $temp 'isolated data'
    New-Item -ItemType Directory -Path $data | Out-Null
    $conf = Join-Path $data 'coolcoin.conf'
    $listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Loopback, 0)
    $listener.Start()
    $port = $listener.LocalEndpoint.Port
    $listener.Stop()
    # Isolated credentials avoid the pre-cookie startup race during -rpcwait.
    $rpcPassword = [Guid]::NewGuid().ToString('N') + [Guid]::NewGuid().ToString('N')
    @"
regtest=1
server=1
listen=0
networkactive=0
dnsseed=0
fallbackfee=0.001
rpcuser=rc4_ci
rpcpassword=$rpcPassword
[regtest]
rpcport=$port
"@ | Set-Content -Encoding ascii $conf
    # Test the deployed package without MSYS2 or developer Qt DLLs on PATH.
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    function Rpc {
        $output = & $cli "-datadir=$data" "-conf=$conf" @args
        if ($LASTEXITCODE -ne 0) { throw "RPC failed: $args" }
        return $output
    }
    & "$app/bin/coolcoind.exe" --version
    if ($LASTEXITCODE -ne 0) { throw "Packaged daemon failed to start: $LASTEXITCODE" }
    & $cli --version
    if ($LASTEXITCODE -ne 0) { throw "Packaged CLI failed to start: $LASTEXITCODE" }
    & "$app/bin/minerd.exe" --version
    if ($LASTEXITCODE -ne 0) { throw "Packaged CPUminer failed" }
    $node = Start-Process -FilePath "$app/bin/coolcoind.exe" -ArgumentList @("-datadir=`"$data`"", "-conf=`"$conf`"") -PassThru -RedirectStandardOutput "$temp/node.out" -RedirectStandardError "$temp/node.err"
    $chain = Rpc -rpcwait -rpcwaittimeout=120 getblockchaininfo | ConvertFrom-Json
    if ($chain.chain -ne 'regtest') { throw 'Not isolated regtest' }
    $net = Rpc getnetworkinfo | ConvertFrom-Json
    if ($net.networkactive -or $net.connections -ne 0 -or $net.version -ne 270304) { throw 'Unexpected network state' }
    Rpc createwallet coolwallet | Out-Null
    $addr = (Rpc -rpcwallet=coolwallet getnewaddress "" legacy)
    $blocks = @(Rpc generatetoaddress 101 $addr | ConvertFrom-Json)
    if ($blocks.Count -ne 101) { throw 'Block generation failed' }
    $dest = (Rpc -rpcwallet=coolwallet getnewaddress)
    $tx = Rpc -rpcwallet=coolwallet sendtoaddress $dest 1
    Rpc getmempoolentry $tx | Out-Null
    Rpc generatetoaddress 1 $addr | Out-Null
    $confirmed = Rpc -rpcwallet=coolwallet gettransaction $tx | ConvertFrom-Json
    if ($confirmed.confirmations -lt 1) { throw 'Transaction not confirmed' }
    $backup = Join-Path $temp 'test-wallet.dat'
    Rpc -rpcwallet=coolwallet backupwallet $backup | Out-Null
    Rpc restorewallet restored $backup | Out-Null
    $restored = Rpc -rpcwallet=restored getwalletinfo | ConvertFrom-Json
    if ($restored.format -ne 'sqlite' -or $restored.txcount -lt 1) { throw 'Backup restore failed' }
    $env:COOLCOIN_CLI = $cli
    $env:COOLCOIN_DATADIR = $data
    $env:COOLCOIN_CONF = $conf
    $env:COOLCOIN_WALLET = 'coolwallet'
    $gui = Start-Process -FilePath "$app/CoolWallet.exe" -WorkingDirectory $app -PassThru
    Start-Sleep -Seconds 20
    $gui.Refresh()
    if ($gui.HasExited) { throw "GUI exited: $($gui.ExitCode)" }
    Stop-Process -Id $gui.Id
    Rpc stop | Out-Null
    if (-not $node.WaitForExit(60000)) { throw 'Test node did not stop' }

    # Start exactly as a new user does, on the real network.
    Remove-Item Env:COOLCOIN_CLI, Env:COOLCOIN_DATADIR, Env:COOLCOIN_CONF, Env:COOLCOIN_WALLET
    Start-Process -FilePath "$app/START-COOLWALLET.bat" -WorkingDirectory $app
    $live = @("-datadir=$app\data", "-conf=$app\data\coolcoin.conf")
    $height = 0
    for ($i = 0; $i -lt 360 -and $height -lt 41212; $i++) {
        Start-Sleep -Seconds 5
        $out = & $cli @live getblockcount 2>$null
        if ($LASTEXITCODE -eq 0) { $height = [int]$out }
    }
    Write-Host "First start reached main network block $height"
    if ($height -lt 41212) { Get-Content "$app/data/debug.log" -Tail 40; throw 'Did not sync' }
    if ((& $cli @live getblockhash 41212) -ne '00000000017f8e9b22db2088936f1bb9e10c34a8a05e2a4e243f648a1adf12c2') { throw 'Wrong chain' }
    if (-not ((& $cli @live listwallets | Out-String) -match 'coolwallet')) { throw 'No wallet created' }
    if (-not (Get-Process CoolWallet -ErrorAction SilentlyContinue)) { throw 'GUI not running' }
    Get-Process CoolWallet | Stop-Process
    & $cli @live stop | Out-Null
    Start-Sleep -Seconds 15
    Write-Host 'WINDOWS v27.3.4 NATIVE PACKAGE RUNTIME PASS: regtest generation, transaction confirmation, backup restoration, GUI startup, CPUminer executable'
} finally {
    if ($gui -and -not $gui.HasExited) { Stop-Process -Id $gui.Id -ErrorAction SilentlyContinue }
    if ($node -and -not $node.HasExited) {
        & $cli "-datadir=$data" "-conf=$conf" stop | Out-Null
        if (-not $node.WaitForExit(30000)) { Stop-Process -Id $node.Id -Force }
    }
    if (Test-Path "$temp/node.out") { Get-Content "$temp/node.out" -Tail 30 }
    if (Test-Path "$temp/node.err") { Get-Content "$temp/node.err" -Tail 30 }
    $env:PATH = $oldPath
    Remove-Item -LiteralPath $temp -Recurse -Force
}
