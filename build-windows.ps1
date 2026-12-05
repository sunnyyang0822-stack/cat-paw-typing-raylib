param([switch]$WithClackClack)

$ErrorActionPreference = 'Stop'

function Export-OriginalKeyboardSounds([string]$Original) {
    $exe = Join-Path $Original 'clack-clack.exe'
    $sounds = @(
        @{ Name = 'mx-clear.wav'; Offset = 0x413e22; Length = 7127; Hash = '414e4468cb3eb26029a8df72b2ca37dbc8b5d270f9806357e4fae3e0893b940b' },
        @{ Name = 'mx-blue.wav'; Offset = 0x412dcb; Length = 4154; Hash = '269874f42d4b19145e6111c5d852e18b017c041251c24fb251a68b53f8a25268' }
    )
    $audio = Join-Path $Original 'keyboard-audio'
    $pending = @($sounds | Where-Object {
        $path = Join-Path $audio $_.Name
        -not (Test-Path -LiteralPath $path) -or (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine $_.Hash
    })
    if ($pending.Count -eq 0) { return }

    $exeHash = '8957eb14bb1c77edccc83658aa841038e289a060748ef84eef92e763f69ddd42'
    if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ine $exeHash) {
        throw 'The Clack-Clack executable does not match v0.2.35. Keyboard audio extraction requires that release.'
    }
    if (-not ('System.IO.Compression.BrotliStream' -as [type])) {
        throw 'Run build-windows.ps1 -WithClackClack in PowerShell 7 to unpack the original keyboard recordings.'
    }
    New-Item -ItemType Directory -Path $audio -Force | Out-Null
    $bytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $exe).Path)
    foreach ($sound in $pending) {
        $compressed = [IO.MemoryStream]::new($bytes, $sound.Offset, $sound.Length, $false)
        $decoded = [IO.MemoryStream]::new()
        $stream = [IO.Compression.BrotliStream]::new($compressed, [IO.Compression.CompressionMode]::Decompress)
        try {
            $stream.CopyTo($decoded)
            $wav = $decoded.ToArray()
            $decoded.Position = 0
            if ((Get-FileHash -InputStream $decoded -Algorithm SHA256).Hash -ine $sound.Hash) {
                throw "Original keyboard recording checksum mismatch for $($sound.Name)."
            }
            [IO.File]::WriteAllBytes((Join-Path $audio $sound.Name), $wav)
        } finally {
            $stream.Dispose()
            $compressed.Dispose()
            $decoded.Dispose()
        }
    }
}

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
        Export-OriginalKeyboardSounds $original
    }
    & $compiler.Source '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-O2' '-mwindows' '-static' `
        "-I$raylib/include" 'src/main.cpp' 'src/ClackCompanion.cpp' 'src/WindowsInput.cpp' 'src/WindowsPracticeImport.cpp' 'src/WindowsPracticeWorker.cpp' 'src/PracticeAudio.cpp' 'src/PracticeProfile.cpp' "$raylib/lib/libraylib.a" `
        '-lopengl32' '-lgdi32' '-lwinmm' '-ldwmapi' '-lcomctl32' '-lcomdlg32' '-limm32' '-lruntimeobject' '-lwindowscodecs' '-lshcore' '-lshlwapi' '-lxmllite' '-lquery' '-lshell32' '-lole32' '-loleaut32' '-luuid' `
        '-o' "$output/CatPawTyping.exe"
    if ($LASTEXITCODE -ne 0) {
        throw "C++ build failed with exit code $LASTEXITCODE."
    }

    Copy-Item -LiteralPath "$raylib/LICENSE" -Destination "$output/raylib-LICENSE.txt"
    Write-Output "Ready: $output/CatPawTyping.exe"
} finally {
    Pop-Location
}
