param([string]$BinaryPath, [string]$OutputDirectory)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
if (!$OutputDirectory) { $OutputDirectory=Join-Path $project 'out\BloodyTube-windows-x64' }
$OutputDirectory=[IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path $OutputDirectory) { throw "A pasta de saída já existe: $OutputDirectory. Escolha outra com -OutputDirectory." }
$deps=Join-Path $project 'out\windows-deps'
$zip=Join-Path $deps 'ffmpeg.zip'
$expanded=Join-Path $deps 'ffmpeg'
$name='ffmpeg-n9.1-71-g6642cd76fc-win64-lgpl-shared-9.1.zip'
$url="https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2027-01-01-12-40/$name"
$sha='acead485c36f4b4835981f8c93181ee6350027a7d18563e92fc76e8de64ff3f7'
New-Item -ItemType Directory -Force $deps | Out-Null
if (!(Test-Path $zip)) { Invoke-WebRequest $url -OutFile $zip }
if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha) { throw 'SHA-256 do FFmpeg inválido.' }
if (!(Test-Path $expanded)) { Expand-Archive -LiteralPath $zip -DestinationPath $expanded }
$ff=Get-ChildItem $expanded -Directory | Select-Object -First 1
if (!$ff -or !(Test-Path (Join-Path $ff.FullName 'lib\avformat.lib'))) { throw 'Distribuição FFmpeg incompleta.' }
if (!$BinaryPath) {
    $vendor=Join-Path $project 'packages\audio\vendor\ffmpeg'
    New-Item -ItemType Directory -Force $vendor | Out-Null
    Copy-Item -LiteralPath (Join-Path $ff.FullName 'include'),(Join-Path $ff.FullName 'lib') -Destination $vendor -Recurse -Force
    $clang='C:\Program Files\LLVM\bin\clang.exe'
    if (!(Test-Path $clang)) { $clang=(Get-Command clang.exe -ErrorAction Stop).Source }
    $blood=(Get-Command blood.exe -ErrorAction Stop).Source
    if ((& $blood --version) -notmatch '0\.0\.29') { throw 'É necessário Blood 0.0.29.' }
    $vswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
    if (!$env:LIB -and (Test-Path $vswhere)) {
        $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (!$vs) { throw 'Instale Visual Studio Build Tools com C++ e Windows SDK.' }
        $vcvars=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
        $vars=& cmd.exe /d /c "call `"$vcvars`" >nul && set"
        if ($LASTEXITCODE -ne 0) { throw 'Falha ao carregar o SDK.' }
        foreach ($line in $vars) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process') } }
    }
    $env:BLOOD_CC=$clang
    $env:BLOOD_CPU='generic'
    $env:Path="$(Split-Path -Parent $clang);$env:Path"
    $build=Join-Path $project 'out\windows-build'
    New-Item -ItemType Directory -Force $build | Out-Null
    $BinaryPath=Join-Path $build 'BloodyTube.exe'
    Push-Location $project
    try {
        & $blood build gui.main --opt 3 -o $BinaryPath
        if ($LASTEXITCODE -ne 0) { throw "Blood falhou com código $LASTEXITCODE." }
    } finally { Pop-Location }
}
if (!(Test-Path -LiteralPath $BinaryPath)) { throw 'Executável não encontrado.' }
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
Copy-Item -LiteralPath $BinaryPath -Destination (Join-Path $OutputDirectory 'BloodyTube.exe')
$editbin=(Get-Command editbin.exe -ErrorAction Stop).Source
& $editbin /nologo /SUBSYSTEM:WINDOWS (Join-Path $OutputDirectory 'BloodyTube.exe')
if ($LASTEXITCODE -ne 0) { throw 'Falha ao configurar o subsistema gráfico do executável.' }
$icon=Join-Path $project 'packages\gui\icon.ico'
& (Join-Path $PSScriptRoot 'set-windows-icon.ps1') -Icon $icon -Executable (Join-Path $OutputDirectory 'BloodyTube.exe')
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (!(Test-Path $csc)) { throw 'Compilador .NET Framework 4.x não encontrado.' }
& $csc /nologo /target:winexe /platform:x64 "/out:$(Join-Path $OutputDirectory 'bloodytube-signin.exe')" "/win32icon:$icon" /reference:System.Windows.Forms.dll,System.Drawing.dll,System.Security.dll,System.Net.Http.dll,System.Web.dll,System.Web.Extensions.dll (Join-Path $PSScriptRoot 'windows-signin.cs')
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar o auxiliar de login.' }
Copy-Item -Path (Join-Path $ff.FullName 'bin\*.dll') -Destination $OutputDirectory
Copy-Item -LiteralPath (Join-Path $project 'assets') -Destination $OutputDirectory -Recurse
Copy-Item -LiteralPath (Join-Path $project 'LICENSE'),(Join-Path $project 'THIRD-PARTY.md') -Destination $OutputDirectory
Copy-Item -LiteralPath (Join-Path $project 'docs\windows.md') -Destination (Join-Path $OutputDirectory 'WINDOWS.md')
Get-ChildItem $ff.FullName -File | Where-Object { $_.Name -match '^(license|copying|readme)' } | Copy-Item -Destination $OutputDirectory
@"
FFmpeg shared LGPL build
Source distribution and build information
https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/autobuild-2027-01-01-12-40
https://github.com/FFmpeg-Builds/FFmpeg-Builds
Archive SHA-256
$sha
"@ | Set-Content -LiteralPath (Join-Path $OutputDirectory 'FFmpeg-source.txt') -Encoding UTF8
Write-Output "Pacote portátil criado em $OutputDirectory"
