$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot/.."
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    function Invoke-NativeTest([string]$name, [string[]]$sources) {
        $exe = "build/$name.exe"
        & g++.exe -O2 -std=c++17 -Wall -Wextra -Isrc @sources -o $exe
        if ($LASTEXITCODE) { throw "$name compilation failed ($LASTEXITCODE)" }
        & "./$exe"
        if ($LASTEXITCODE) { throw "$name failed ($LASTEXITCODE)" }
    }
    Invoke-NativeTest 'game_test' @('tests/game_test.cpp', 'src/game.cpp')
    Invoke-NativeTest 'sound_test' @('tests/sound_test.cpp')
} finally {
    Pop-Location
}
