# Builds the Windows release: the Release build, the zip and the installer (Inno Setup 6) of the version of src\common\version.h.
# The files are written in the folder which contains the repository (OpenPostPro-v<version>-win64.zip and -setup.exe).
# Usage: tools\build-release.ps1 [-NoBuild] [-NoSetup]
param([switch]$NoBuild, [switch]$NoSetup)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$proj = Join-Path $repo 'openpostpro'
$release = Join-Path $proj 'x64\Release'

# the version is the one of the program
$header = Get-Content (Join-Path $proj 'src\common\version.h') -Raw
$parts = 'MAJOR', 'MINOR', 'PATCH' | ForEach-Object { [regex]::Match($header, "APP_VERSION_$_\s+(\d+)").Groups[1].Value }
$version = $parts -join '.'
$name = "OpenPostPro-v$version-win64"
$out = Split-Path $repo -Parent
if (Get-Process openpostpro -ErrorAction SilentlyContinue) { throw 'openpostpro is running: quit it first.' }

if (-not $NoBuild) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $msbuild = & $vswhere -latest -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    & $msbuild (Join-Path $proj 'openpostpro.vcxproj') /p:Configuration=Release /p:Platform=x64 /m /v:m /nologo
    if ($LASTEXITCODE -ne 0) { throw 'build failed' }
}

# the folder of the release: the program, its resources, the documentation with the examples, the licenses
$stage = Join-Path $env:TEMP "opp_release\$name"
if (Test-Path (Split-Path $stage)) { Remove-Item -Recurse -Force (Split-Path $stage) }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item (Join-Path $release 'openpostpro.exe'), (Join-Path $release 'freetype.dll') $stage
# the C++ runtime beside the program (the three libraries it imports): nothing to install, no administrator rights, the same in the zip
$vsroot = & (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe') -latest -property installationPath
$crt = Get-ChildItem (Join-Path $vsroot 'VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT') -Directory | Sort-Object FullName | Select-Object -Last 1
if ($null -eq $crt) { throw 'the redistributable C++ runtime of Visual Studio was not found' }
foreach ($dll in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') { Copy-Item (Join-Path $crt.FullName $dll) $stage }
$resources = @{ 'lang' = 'lang'; 'fonts' = 'fonts'; 'src\shaders' = 'shaders'; 'textures' = 'textures'; 'postpro' = 'postpro'; 'script' = 'script'; 'simulator' = 'simulator'; 'driver' = 'driver' }
foreach ($source in $resources.Keys) {
    $target = Join-Path $stage $resources[$source]
    New-Item -ItemType Directory -Force $target | Out-Null
    Get-ChildItem (Join-Path $proj $source) -File | Where-Object { $_.Extension -ne '.pyc' } | Copy-Item -Destination $target
}
Copy-Item -Recurse (Join-Path $repo 'docs') (Join-Path $stage 'docs')
# the folders which an editor keeps beside the documents (.src ...) are not part of them
Get-ChildItem (Join-Path $stage 'docs') -Recurse -Directory -Force | Where-Object { $_.Name.StartsWith('.') } | Remove-Item -Recurse -Force
Copy-Item (Join-Path $repo 'LICENSE'), (Join-Path $repo 'THIRD_PARTY_LICENSES.md'), (Join-Path $repo 'README.md'), (Join-Path $repo 'README.fr.md') $stage

$zip = Join-Path $out "$name.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
"{0} ({1:N1} MB)" -f $zip, ((Get-Item $zip).Length / 1MB)

if (-not $NoSetup) {
    $iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") |
        Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $iscc) { throw 'Inno Setup 6 is not installed (https://jrsoftware.org/isinfo.php)' }
    & $iscc /Qp "/DVersion=$version" "/DStageDir=$stage" "/DOutputDir=$out" "/DRepoDir=$repo" (Join-Path $PSScriptRoot 'installer\OpenPostPro.iss')
    if ($LASTEXITCODE -ne 0) { throw 'the installer could not be built' }
    $setup = Join-Path $out "$name-setup.exe"
    "{0} ({1:N1} MB)" -f $setup, ((Get-Item $setup).Length / 1MB)
}
