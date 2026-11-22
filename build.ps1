param([switch]$Package)
$ErrorActionPreference = 'Stop'
$workspace = Split-Path $PSScriptRoot -Parent
$toolRoot = Join-Path $workspace '.tools'
$qtRoot = Join-Path $toolRoot 'naval-qt\6.8.3\mingw_64'
$compilerRoot = Join-Path $toolRoot 'naval-qt\Tools\mingw1310_64\bin'
$cmake = Join-Path $toolRoot 'naval-python\Scripts\cmake.exe'
$ctest = Join-Path $toolRoot 'naval-python\Scripts\ctest.exe'
$ninja = Join-Path $toolRoot 'naval-python\Scripts\ninja.exe'
$buildDir = Join-Path $PSScriptRoot 'build'
$originalPath = $env:PATH
try {
    $env:PATH = "$compilerRoot;$qtRoot\bin;$env:PATH"
    & $cmake -S $PSScriptRoot -B $buildDir -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_CXX_COMPILER=$compilerRoot\g++.exe" "-DCMAKE_PREFIX_PATH=$qtRoot" -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
    & $cmake --build $buildDir --parallel 4
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
    & $ctest --test-dir $buildDir --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    if ($Package) {
        $distDir = Join-Path $PSScriptRoot 'dist'
        New-Item -ItemType Directory -Force -Path $distDir | Out-Null
        Copy-Item -LiteralPath "$buildDir\naval_desktop.exe","$buildDir\naval_cli.exe" -Destination $distDir
        & "$qtRoot\bin\windeployqt.exe" --release --qmldir "$PSScriptRoot\ui" --no-translations "$distDir\naval_desktop.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed' }
        Copy-Item -LiteralPath "$qtRoot\plugins\platforms\qoffscreen.dll" -Destination "$distDir\platforms"
        Copy-Item -LiteralPath "$compilerRoot\libstdc++-6.dll","$compilerRoot\libgcc_s_seh-1.dll","$compilerRoot\libwinpthread-1.dll" -Destination $distDir
        Copy-Item -LiteralPath "$PSScriptRoot\README.md","$PSScriptRoot\VALIDATION.md","$PSScriptRoot\REVIEW.md" -Destination $distDir
        New-Item -ItemType Directory -Force -Path "$distDir\examples" | Out-Null
        Copy-Item -LiteralPath "$PSScriptRoot\examples\box.json","$PSScriptRoot\examples\box-trim.json","$PSScriptRoot\examples\armament-box.json" -Destination "$distDir\examples"
        & "$distDir\naval_cli.exe" example "$distDir\examples\wigley.json"
        if ($LASTEXITCODE -ne 0) { throw 'Example generation failed' }
    }
} finally { $env:PATH = $originalPath }
