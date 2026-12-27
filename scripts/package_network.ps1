# Run in a Qt 6 MinGW shell. The source executables and user configuration are left intact.
param(
    [string]$Build = "build/network",
    [string]$Destination = "build/packages",
    [string]$MysqlBin = ""
)
$ErrorActionPreference = "Stop"
$qtBin = Split-Path (Get-Command windeployqt.exe).Source
if (!$MysqlBin) { $MysqlBin = $qtBin }
foreach ($name in "LibraryClient", "LibraryServer") {
    $out = Join-Path $Destination $name
    $exe = Join-Path $out "$name.exe"
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $Build "$name.exe") -Destination $exe
    if (Get-Command strip.exe -ErrorAction SilentlyContinue) {
        & strip.exe --strip-debug $exe
        if ($LASTEXITCODE) { throw "strip failed" }
    }
    & windeployqt.exe --release --no-translations --no-opengl-sw --compiler-runtime $exe
    if ($LASTEXITCODE) { throw "Qt deployment failed for $name" }
    if ($name -eq "LibraryServer") {
        $sql = Join-Path $out "sqldrivers"
        New-Item -ItemType Directory -Path $sql -Force | Out-Null
        Copy-Item -LiteralPath (Join-Path $qtBin "..\plugins\sqldrivers\qsqlmysql.dll") -Destination $sql
        foreach ($file in "libmysql.dll", "libssl-3-x64.dll", "libcrypto-3-x64.dll") {
            Copy-Item -LiteralPath (Join-Path $MysqlBin $file) -Destination $out
        }
        Copy-Item -LiteralPath "$PSScriptRoot\..\third_party\httplib\LICENSE" -Destination (Join-Path $out "httplib-LICENSE.txt")
        Copy-Item -LiteralPath "$PSScriptRoot\Caddyfile.example" -Destination $out
    }
    Copy-Item -LiteralPath "$PSScriptRoot\..\docs\network.md" -Destination $out
    Compress-Archive -LiteralPath $out -DestinationPath (Join-Path $Destination "$name.zip") -Force
}
