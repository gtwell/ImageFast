param([string]$BuildDirectory = 'build', [string]$PackageName = 'ImageFast-1.11.0')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$buildRoot=Join-Path $projectRoot $BuildDirectory
$packageRoot=Join-Path $projectRoot ("dist/"+$PackageName+"-win64")
New-Item -ItemType Directory -Force $packageRoot,(Join-Path $packageRoot 'licenses') | Out-Null
Copy-Item -LiteralPath (Join-Path $buildRoot 'ImageFast.exe') -Destination $packageRoot -Force
Copy-Item -LiteralPath (Join-Path $projectRoot 'README.md') -Destination $packageRoot -Force
foreach($file in 'LICENSE','THIRD_PARTY_NOTICES.md'){
 Copy-Item -LiteralPath (Join-Path $projectRoot $file) -Destination $packageRoot -Force
}
Copy-Item -LiteralPath (Join-Path $projectRoot 'docs/validation.md') -Destination $packageRoot -Force
foreach($report in 'branding-validation.md','browser-validation.md','workflow-validation.md','feature-validation.md','zip-validation.md'){
 $reportPath=Join-Path $projectRoot "docs/$report"
 if(Test-Path -LiteralPath $reportPath){Copy-Item -LiteralPath $reportPath -Destination $packageRoot -Force}
}
Copy-Item -Path (Join-Path $projectRoot 'third_party/licenses/*.txt') -Destination (Join-Path $packageRoot 'licenses') -Force
$zigRoot=Join-Path $projectRoot '.tools/zig/ziglang'
if(Test-Path -LiteralPath $zigRoot){
 Copy-Item -LiteralPath (Join-Path $zigRoot 'LICENSE') -Destination (Join-Path $packageRoot 'licenses/zig.txt') -Force
 Copy-Item -LiteralPath (Join-Path $zigRoot 'lib/libcxx/LICENSE.TXT') -Destination (Join-Path $packageRoot 'licenses/libcxx.txt') -Force
 Copy-Item -LiteralPath (Join-Path $zigRoot 'lib/libcxxabi/LICENSE.TXT') -Destination (Join-Path $packageRoot 'licenses/libcxxabi.txt') -Force
 Copy-Item -LiteralPath (Join-Path $zigRoot 'lib/libunwind/LICENSE.TXT') -Destination (Join-Path $packageRoot 'licenses/libunwind.txt') -Force
 Copy-Item -LiteralPath (Join-Path $zigRoot 'lib/libc/mingw/COPYING') -Destination (Join-Path $packageRoot 'licenses/mingw.txt') -Force
}
$zipPath=Join-Path $projectRoot ("dist/"+$PackageName+"-win64.zip")
Compress-Archive -Path $packageRoot -DestinationPath $zipPath -Force
Get-Item -LiteralPath $zipPath | Select-Object FullName,Length
Get-FileHash -LiteralPath $zipPath -Algorithm SHA256
$sourceRoot=Join-Path $projectRoot ("dist/"+$PackageName+"-source")
New-Item -ItemType Directory -Force $sourceRoot,(Join-Path $sourceRoot 'third_party') | Out-Null
foreach($file in 'CMakeLists.txt','README.md','.gitignore','.gitattributes','LICENSE','CONTRIBUTING.md','SECURITY.md','THIRD_PARTY_NOTICES.md','requirements-dev.txt'){
 Copy-Item -LiteralPath (Join-Path $projectRoot $file) -Destination $sourceRoot -Force
}
foreach($directory in 'src','tests','docs','assets','.github'){
 Copy-Item -LiteralPath (Join-Path $projectRoot $directory) -Destination $sourceRoot -Recurse -Force
}
New-Item -ItemType Directory -Force (Join-Path $sourceRoot 'scripts') | Out-Null
Get-ChildItem -LiteralPath (Join-Path $projectRoot 'scripts') -File | ForEach-Object {
 Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $sourceRoot 'scripts') -Force
}
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party/miniz-3.1.2.tar.gz') -Destination (Join-Path $sourceRoot 'third_party') -Force
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party/libwebp-1.6.0.tar.gz') -Destination (Join-Path $sourceRoot 'third_party') -Force
Copy-Item -LiteralPath (Join-Path $projectRoot 'third_party/licenses') -Destination (Join-Path $sourceRoot 'third_party') -Recurse -Force
$sourceZip=Join-Path $projectRoot ("dist/"+$PackageName+"-source.zip")
Compress-Archive -Path $sourceRoot -DestinationPath $sourceZip -Force
Get-Item -LiteralPath $sourceZip | Select-Object FullName,Length
$checksumLines=@($zipPath,$sourceZip) | ForEach-Object { $hash=Get-FileHash -LiteralPath $_ -Algorithm SHA256; '{0}  {1}' -f $hash.Hash.ToLowerInvariant(),(Split-Path -Leaf $_) }
[IO.File]::WriteAllLines((Join-Path $projectRoot "dist/$PackageName-SHA256SUMS.txt"),[string[]]$checksumLines,[Text.UTF8Encoding]::new($false))
