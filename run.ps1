$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot 'dist\naval_desktop.exe'
if (!(Test-Path -LiteralPath $exe)) { throw 'Run build.ps1 -Package first.' }
& $exe
