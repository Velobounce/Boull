param([switch]$Online)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$test = Join-Path $root 'build\Release\BoullPresenceTest.exe'
if (-not (Test-Path -LiteralPath $test)) { throw 'Compile o target BoullPresenceTest em Release primeiro.' }
if ($Online) { & $test --online } else { & $test }
if ($LASTEXITCODE -ne 0) { throw "Teste de presença falhou: $LASTEXITCODE" }
