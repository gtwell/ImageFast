param([string]$PackageName='ImageFast-1.11.0', [string]$MakeNSIS='', [string]$BuildDirectory='build')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if(!$MakeNSIS){$MakeNSIS=Join-Path $root '.tools/nsis/Bin/makensis.exe'}
if(!(Test-Path -LiteralPath $MakeNSIS)){throw 'Set -MakeNSIS to your NSIS makensis.exe path.'}
& (Join-Path $PSScriptRoot 'package.ps1') -PackageName $PackageName -BuildDirectory $BuildDirectory
$payload=Join-Path $root "dist/$PackageName-win64"
$output=Join-Path $root "dist/$PackageName-setup.exe"
& $MakeNSIS /V2 /INPUTCHARSET UTF8 "/DPAYLOAD=$payload" "/DOUTPUT=$output" (Join-Path $PSScriptRoot 'installer.nsi')
if($LASTEXITCODE -ne 0){throw 'NSIS build failed'}
Get-Item -LiteralPath $output | Select-Object FullName,Length
$releaseFiles=@("dist/$PackageName-win64.zip","dist/$PackageName-source.zip","dist/$PackageName-setup.exe")
$checksumLines=$releaseFiles | ForEach-Object { $file=Join-Path $root $_; $hash=Get-FileHash -LiteralPath $file -Algorithm SHA256; '{0}  {1}' -f $hash.Hash.ToLowerInvariant(),(Split-Path -Leaf $file) }
[IO.File]::WriteAllLines((Join-Path $root "dist/$PackageName-SHA256SUMS.txt"),[string[]]$checksumLines,[Text.UTF8Encoding]::new($false))
