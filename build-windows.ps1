$ErrorActionPreference = 'Stop'

Push-Location -LiteralPath $PSScriptRoot
try {
    $compiler = Get-Command 'g++.exe' -CommandType Application -ErrorAction SilentlyContinue
    if (-not $compiler -or (& $compiler.Source -dumpmachine) -ne 'x86_64-w64-mingw32') {
        throw 'Add the 64-bit MinGW-w64 g++.exe to PATH, then run this script again.'
    }

    $package = 'raylib-5.5_win64_mingw-w64'
    $deps = 'build/deps'
    $raylib = "$deps/$package"
    $archive = "$raylib.zip"
    $output = 'build/windows'
    New-Item -ItemType Directory -Force -Path $deps, $output | Out-Null

    if (-not (Test-Path -LiteralPath "$raylib/include/raylib.h") -or
        -not (Test-Path -LiteralPath "$raylib/lib/libraylib.a") -or
        -not (Test-Path -LiteralPath "$raylib/LICENSE")) {
        if (-not (Test-Path -LiteralPath $archive)) {
            $download = "$archive.part"
            Invoke-WebRequest -UseBasicParsing -Uri "https://github.com/raysan5/raylib/releases/download/5.5/$package.zip" -OutFile $download
            Move-Item -LiteralPath $download -Destination $archive
        }
        Expand-Archive -LiteralPath $archive -DestinationPath $deps -Force
    }

    & $compiler.Source '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-O2' '-mwindows' '-static' `
        "-I$raylib/include" 'src/main.cpp' "$raylib/lib/libraylib.a" '-lopengl32' '-lgdi32' '-lwinmm' `
        '-o' "$output/CatPawTyping.exe"
    if ($LASTEXITCODE -ne 0) {
        throw "C++ build failed with exit code $LASTEXITCODE."
    }

    Copy-Item -LiteralPath "$raylib/LICENSE" -Destination "$output/raylib-LICENSE.txt"
    Write-Output "Ready: $output/CatPawTyping.exe"
} finally {
    Pop-Location
}
