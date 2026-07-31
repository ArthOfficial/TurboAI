param(
    [switch]$VerifyOnly,
    [string]$OutputDirectory = 'dist'
)

$root = Split-Path -Parent $PSScriptRoot
$release = Join-Path $root 'out\build\win32-release\TurboAI.exe'
$dist = Join-Path $root $OutputDirectory
$portable = Join-Path $dist 'portable'
$readme = Join-Path $root 'README.txt'
if (-not (Test-Path -LiteralPath $release)) { throw 'Release TurboAI.exe is missing.' }
if (-not (Test-Path -LiteralPath $readme)) { throw 'README.txt is missing.' }

if ($VerifyOnly) {
    foreach ($artifact in @((Join-Path $dist 'TurboAI.exe'), (Join-Path $dist 'README.txt'),
                              (Join-Path $dist 'TurboAI-portable.zip'), (Join-Path $dist 'TurboAI-Setup.exe'))) {
        if (-not (Test-Path -LiteralPath $artifact)) { throw "Release artifact is missing: $artifact" }
        if ((Get-Item -LiteralPath $artifact).Length -eq 0) { throw "Release artifact is empty: $artifact" }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $portable 'TurboAI.exe'))) { throw 'Portable TurboAI.exe is missing.' }
    if (-not (Test-Path -LiteralPath (Join-Path $portable 'README.txt'))) { throw 'Portable README.txt is missing.' }
    if (Test-Path -LiteralPath (Join-Path $portable 'TurboAI.ini')) { throw 'TurboAI.ini must not be packaged.' }
    Write-Output 'Release package verification passed.'
    exit 0
}

if (Test-Path -LiteralPath $dist) { Remove-Item -LiteralPath $dist -Recurse -Force }
New-Item -ItemType Directory -Path $portable -Force | Out-Null
Copy-Item -LiteralPath $release -Destination (Join-Path $dist 'TurboAI.exe')
Copy-Item -LiteralPath $readme -Destination (Join-Path $dist 'README.txt')
Copy-Item -LiteralPath $release -Destination (Join-Path $portable 'TurboAI.exe')
Copy-Item -LiteralPath $readme -Destination (Join-Path $portable 'README.txt')
Compress-Archive -Path (Join-Path $portable '*') -DestinationPath (Join-Path $dist 'TurboAI-portable.zip') -Force

$iexpress = Join-Path $env:SystemRoot 'System32\iexpress.exe'
$setup = Join-Path $dist 'TurboAI-Setup.exe'
$staging = Join-Path $dist 'installer-staging'
New-Item -ItemType Directory -Path $staging -Force | Out-Null
Copy-Item -LiteralPath $release -Destination (Join-Path $staging 'TurboAI.exe')
Copy-Item -LiteralPath $readme -Destination (Join-Path $staging 'README.txt')
Copy-Item -LiteralPath (Join-Path $root 'installer\install.cmd') -Destination (Join-Path $staging 'install.cmd')
$sed = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=0
HideExtractAnimation=1
UseLongFileName=1
InsideCompressed=1
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=
DisplayLicense=
FinishMessage=TurboAI was installed for the current Windows user.
TargetName=$setup
FriendlyName=TurboAI Setup
AppLaunched=install.cmd
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
SourceFiles=SourceFiles
[SourceFiles]
SourceFiles0=$staging\
[SourceFiles0]
%FILE0%= 
%FILE1%= 
%FILE2%= 
[Strings]
FILE0=TurboAI.exe
FILE1=README.txt
FILE2=install.cmd
"@
$sedPath = Join-Path $dist 'TurboAI-Setup.sed'
Set-Content -LiteralPath $sedPath -Value $sed -Encoding ASCII
& $iexpress /N $sedPath
$iexpressExitCode = $LASTEXITCODE
# IExpress can return a nonzero exit code even after starting its asynchronous
# package writer. The newly-created setup file is the reliable completion test.
$deadline = (Get-Date).AddSeconds(15)
while ((-not (Test-Path -LiteralPath $setup)) -and ((Get-Date) -lt $deadline)) {
    Start-Sleep -Milliseconds 250
}
if (-not (Test-Path -LiteralPath $setup)) {
    throw "IExpress did not create the setup file (exit code $iexpressExitCode)."
}
if ((Get-Item -LiteralPath $setup).Length -eq 0) {
    throw 'IExpress created an empty setup file.'
}
Remove-Item -LiteralPath $staging -Recurse -Force
Remove-Item -LiteralPath $sedPath -Force
Get-ChildItem -LiteralPath $dist -Filter '~TurboAI-Setup*.CAB' -File | Remove-Item -Force
Write-Output "Created $(Join-Path $dist 'TurboAI-portable.zip')"
Write-Output "Created $(Join-Path $dist 'TurboAI.exe')"
Write-Output "Created $setup"
