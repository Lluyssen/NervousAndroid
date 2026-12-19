# Build Windows reproductible de Nervous.
# Prerequis : Visual Studio 2022 (ou Build Tools) avec "Developpement Desktop en C++",
#             CMake >= 3.16, acces Internet (telechargement de SDL3 au premier build).
# Usage     : powershell -ExecutionPolicy Bypass -File build_windows.ps1 [-Config Release]
# Sortie    : dist\Nervous-windows-x64\ (exe) et dist\Nervous-windows-x64.zip

param(
    [string]$Config = "Release",
    [string]$BuildDir = "build-windows"
)

$ErrorActionPreference = "Stop"
Set-Location -Path $PSScriptRoot

$PackageName = "Nervous-windows-x64"
$DistDir = Join-Path "dist" $PackageName
$ZipPath = Join-Path "dist" "$PackageName.zip"

# CMake : celui du PATH, sinon celui fourni avec Visual Studio (composant "Outils CMake C++").
$CMake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $CMake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        $candidate = Join-Path "$vs" "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        if ($vs -and (Test-Path $candidate)) { $CMake = $candidate }
    }
}
if (-not $CMake) {
    throw "CMake introuvable. Installez-le : 'winget install --id Kitware.CMake -e' (ou https://cmake.org/download/, cocher 'Add CMake to the system PATH'), puis rouvrez le terminal."
}
Write-Host "CMake : $CMake"

Write-Host "== Configuration CMake ($Config, x64)"
& $CMake -S . -B $BuildDir -A x64 -DNERVOUS_FETCH_SDL3=ON
if ($LASTEXITCODE -ne 0) { throw "Echec de la configuration CMake" }

Write-Host "== Compilation"
& $CMake --build $BuildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { throw "Echec de la compilation" }

Write-Host "== Assemblage de $DistDir"
if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

# Le jeu lance nervous_server.exe depuis son propre dossier (mode "Heberger") :
# les deux executables doivent rester cote a cote.
foreach ($exe in @("nervous_game.exe", "nervous_server.exe")) {
    $src = Join-Path (Join-Path $BuildDir $Config) $exe
    if (-not (Test-Path $src)) { throw "Introuvable : $src" }
    Copy-Item $src $DistDir
}
Copy-Item "README.md" $DistDir
@"
Nervous - version Windows portable
==================================
Lancer : double-cliquer sur nervous_game.exe
Garder nervous_server.exe dans le meme dossier (necessaire pour "Heberger").
Sauvegarde : %APPDATA%\NervousGame\save.txt
Rien a installer : SDL3 et le runtime C++ sont integres aux executables.
"@ | Set-Content -Encoding ASCII (Join-Path $DistDir "LISEZMOI.txt")

Compress-Archive -Path (Join-Path $DistDir "*") -DestinationPath $ZipPath
Write-Host "== Termine"
Get-ChildItem $DistDir | Format-Table Name, Length
Write-Host "Archive : $ZipPath"
