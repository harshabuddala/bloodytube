param([switch]$Test)
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot/.."
try {
    New-Item -ItemType Directory -Force out | Out-Null
    $csc = "$env:SystemRoot/Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    $options = @('/nologo','/platform:x64','/optimize+','/r:System.Security.dll','/r:System.Windows.Forms.dll',
        '/r:System.Web.Extensions.dll','windows\SignIn.cs','windows\Browser.cs','windows\Vault.cs')
    & $csc /target:winexe /win32manifest:windows\signin.manifest /win32icon:packages\gui\bloodytube.ico /out:out\bloodytube-signin.exe @options
    if ($LASTEXITCODE) { throw 'Sign-in build failed' }
    if ($Test) {
        & $csc /main:SessionTests /out:out\session-tests.exe @options windows\SessionTests.cs
        if ($LASTEXITCODE) { throw 'Test build failed' }
        & ./out/session-tests.exe
        if ($LASTEXITCODE) { throw 'Session tests failed' }
    }
} finally { Pop-Location }
