$ErrorActionPreference = 'Stop'
$base = Join-Path (Split-Path $PSScriptRoot) '2554411-huangchuxiong'
$work = Join-Path ([IO.Path]::GetTempPath()) ('DeckBuilder-2553829-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
Write-Host "Temporary build directory $work"
foreach ($item in 'Classes','Tests','CMakeLists.txt') {
    Copy-Item -LiteralPath (Join-Path $base $item) -Destination $work -Recurse
}
Push-Location $work
try {
    git apply --ignore-space-change --whitespace=nowarn (Join-Path $PSScriptRoot 'integration.patch')
    if ($LASTEXITCODE) { throw 'Baseline mismatch' }
    foreach ($entry in (Import-Csv (Join-Path $PSScriptRoot 'comparison.csv'))) {
        $path = Join-Path $work $entry.path
        if ($entry.role -eq 'new') {
            if (Test-Path -LiteralPath $path) { throw "Unexpected existing file $path" }
            [IO.Directory]::CreateDirectory((Split-Path $path)) | Out-Null
            Copy-Item -LiteralPath (Join-Path $PSScriptRoot $entry.path) -Destination $path
        }
        $bytes = [Text.Encoding]::UTF8.GetBytes([Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes($path)).Replace("`r`n","`n"))
        $digest = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($bytes)).Replace('-','')
        if ($digest -ne $entry.integrated_sha256_lf) { throw "Checksum mismatch $path" }
    }
    foreach ($suite in 'Adventure','Acceptance','Expansion') {
        cmake -S "Tests/$suite" -B "build-$suite" -G 'Visual Studio 17 2022' -A Win32
        if ($LASTEXITCODE) { throw "Configure $suite" }
        cmake --build "build-$suite" --config Release
        if ($LASTEXITCODE) { throw "Build $suite" }
        ctest --test-dir "build-$suite" -C Release --output-on-failure
        if ($LASTEXITCODE) { throw "Test $suite" }
    }
} finally {
    Pop-Location
}

