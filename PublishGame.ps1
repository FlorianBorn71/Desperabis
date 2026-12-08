[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw 'Visual Studio Installer (vswhere.exe) is required to locate MSBuild.'
}
$msbuild = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe'
if ($LASTEXITCODE -ne 0 -or -not $msbuild) { throw 'Cannot locate MSBuild with the Visual C++ build tools.' }
$msbuild = @($msbuild)[0]
$projectDirectory = Join-Path $PSScriptRoot 'Source\NewRenderer\DesperabisGame-DX11'
$gameProject = Join-Path $projectDirectory 'DesperabisGame-DX11.vcxproj'
$common = @('/p:Configuration=Release', '/p:Platform=x64', '/m', '/v:minimal', '/nologo')

Push-Location $PSScriptRoot
try {
    $redist = & $msbuild $gameProject /p:Configuration=Release /p:Platform=x64 -getProperty:VCToolsRedistInstallDir /nologo
    if ($LASTEXITCODE -ne 0 -or -not $redist) { throw 'Cannot locate the Visual C++ redistributable runtime.' }
    $runtimeDirectories = @(Get-ChildItem -LiteralPath (Join-Path "$redist".Trim() 'x64') -Directory -Filter 'Microsoft.VC*.CRT')
    if ($runtimeDirectories.Count -ne 1) { throw 'Expected one x64 Visual C++ CRT redistributable directory.' }
    $runtimeFiles = @(Get-ChildItem -LiteralPath $runtimeDirectories[0].FullName -Filter '*.dll' -File)
    if ($runtimeFiles.Count -eq 0) { throw 'The Visual C++ runtime redistributable directory contains no DLLs.' }

    foreach ($project in @($gameProject, (Join-Path $projectDirectory 'ApplicationUiTests.vcxproj'),
            (Join-Path $projectDirectory 'AudioTests.vcxproj'))) {
        & $msbuild $project @common
        if ($LASTEXITCODE -ne 0) { throw "Release build failed: $project" }
    }
    & (Join-Path $projectDirectory 'x64\Release\ApplicationUiTests\ApplicationUiTests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Release presentation tests failed; nothing was published.' }
    & (Join-Path $projectDirectory 'x64\Release\AudioTests\AudioTests.exe') (Join-Path $PSScriptRoot 'Data\SourceAssets\Original\SAMP')
    if ($LASTEXITCODE -ne 0) { throw 'Release audio tests failed; nothing was published.' }

    $destination = Join-Path $PSScriptRoot 'Bin'
    $executable = Join-Path $PSScriptRoot '_build\DX11\x64\Release\Desperabis-Game-DX11.exe'
    if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) { throw "Missing Release executable: $executable" }
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    foreach ($runtime in $runtimeFiles) {
        Copy-Item -LiteralPath $runtime.FullName -Destination $destination -Force
    }
    Copy-Item -LiteralPath $executable -Destination $destination -Force
    Write-Host "Published Release game and x64 C++ runtime to $destination. Saves and settings were not changed."
} finally {
    Pop-Location
}
