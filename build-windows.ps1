param([switch]$WithClackClack)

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

    if ($WithClackClack) {
        $clackDirectory = 'build/clack-clack'
        $original = "$clackDirectory/original"
        if (-not (Test-Path -LiteralPath "$original/clack-clack.exe") -or
            -not (Test-Path -LiteralPath "$original/WebView2Loader.dll")) {
            $sevenZip = Get-Command '7z.exe' -CommandType Application -ErrorAction SilentlyContinue
            if (-not $sevenZip) {
                throw 'Clack-Clack preparation needs 7-Zip (7z.exe on PATH).'
            }
            New-Item -ItemType Directory -Force -Path $original | Out-Null
            $file = 'Clack-Clack-0.2.35-Windows-x64-setup.exe'
            $installer = "$clackDirectory/$file"
            if (-not (Test-Path -LiteralPath $installer)) {
                $download = "$installer.part"
                $release = "https://github.com/Chingyim/Clack-Clack/releases/download/v0.2.35/$file"
                Invoke-WebRequest -UseBasicParsing -Uri $release -OutFile $download
                Move-Item -LiteralPath $download -Destination $installer
            }
            $expected = 'c7c6f211ec7470bbcd77a77334e9fc9721a1ad35052a9a9128d26aae45b4008f'
            if ((Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash -ine $expected) {
                throw 'The official Clack-Clack installer did not match its published SHA-256.'
            }
            & $sevenZip.Source x $installer clack-clack.exe WebView2Loader.dll "-o$original" -y
            if ($LASTEXITCODE -ne 0) {
                throw "Could not unpack Clack-Clack (exit code $LASTEXITCODE)."
            }
        }
    }
    & $compiler.Source '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-O2' '-mwindows' '-static' `
        "-I$raylib/include" 'src/main.cpp' 'src/ClackCompanion.cpp' "$raylib/lib/libraylib.a" '-lopengl32' '-lgdi32' '-lwinmm' '-ldwmapi' `
        '-o' "$output/CatPawTyping.exe"
    if ($LASTEXITCODE -ne 0) {
        throw "C++ build failed with exit code $LASTEXITCODE."
    }

    Copy-Item -LiteralPath "$raylib/LICENSE" -Destination "$output/raylib-LICENSE.txt"
    Write-Output "Ready: $output/CatPawTyping.exe"
} finally {
    Pop-Location
}
