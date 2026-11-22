param([Parameter(Mandatory=$true)][string]$Python)
$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
$venv = Join-Path $workspace '.tools\naval-python'
$qt = Join-Path $workspace '.tools\naval-qt'
if (!(Test-Path -LiteralPath "$venv\Scripts\python.exe")) {
    & $Python -m venv $venv
    if ($LASTEXITCODE -ne 0) { throw 'Python environment creation failed' }
}
& "$venv\Scripts\python.exe" -m pip install aqtinstall==3.3.0 cmake==4.4.4 ninja==1.13.2
if ($LASTEXITCODE -ne 0) { throw 'Build tool installation failed' }
& "$venv\Scripts\python.exe" -m aqt install-qt windows desktop 6.8.3 win64_mingw --outputdir $qt --archives qtbase qtdeclarative qtsvg qttranslations d3dcompiler_47
if ($LASTEXITCODE -ne 0) { throw 'Qt installation failed' }
& "$venv\Scripts\python.exe" -m aqt install-tool windows desktop tools_mingw1310 qt.tools.win64_mingw1310 --outputdir $qt
if ($LASTEXITCODE -ne 0) { throw 'MinGW installation failed' }
