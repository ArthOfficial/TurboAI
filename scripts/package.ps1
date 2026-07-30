param([switch]$VerifyOnly)

$root = Split-Path -Parent $PSScriptRoot
$release = Join-Path $root 'out\build\win32-release\TurboAI.exe'
$dist = Join-Path $root 'dist'
$portable = Join-Path $dist 'portable'
$readme = Join-Path $root 'README.txt'
if (-not (Test-Path -LiteralPath $release)) { throw 'Release TurboAI.exe is missing.' }
if (-not (Test-Path -LiteralPath $readme)) { throw 'README.txt is missing.' }

if ($VerifyOnly) {
    if (-not (Test-Path -LiteralPath (Join-Path $portable 'TurboAI.exe'))) { throw 'Portable TurboAI.exe is missing.' }
    if (Test-Path -LiteralPath (Join-Path $portable 'TurboAI.ini')) { throw 'TurboAI.ini must not be packaged.' }
    Write-Output 'Portable package verification passed.'
    exit 0
}

if (Test-Path -LiteralPath $dist) { Remove-Item -LiteralPath $dist -Recurse -Force }
New-Item -ItemType Directory -Path $portable -Force | Out-Null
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
if ($LASTEXITCODE -ne 0) { throw 'IExpress could not start the setup build.' }
# IExpress returns before it finalizes TargetName. Keep the SED and staging
# files until it completes so a separate verification process can check it.
Write-Output "Created $(Join-Path $dist 'TurboAI-portable.zip')"
Write-Output "IExpress is creating $setup"
