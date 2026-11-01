$ErrorActionPreference = 'Stop'
$version = 'v1.260327.1-0.20261021115930-1b1647cd9ddf'
$source = Join-Path $env:GOMODCACHE "github.com/xtls/xray-core@$version"
$target = Join-Path $PSScriptRoot 'core'
$original = Join-Path $source 'infra/conf/xray.go'
if (!(Test-Path -LiteralPath $original)) {
    go mod download "github.com/xtls/xray-core@$version"
    if ($LASTEXITCODE -ne 0) { throw 'Pinned Xray source download failed' }
}
if ((Get-FileHash -LiteralPath $original).Hash -ne '01D1808AFC8478373A201990C55D0EF2C037939F083A4CDE96F29CF04135B7BB') {
    throw 'Unexpected Xray source; refusing to apply compatibility patch'
}
if (!(Test-Path (Join-Path $target 'go.mod'))) {
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item -Path "$source/*" -Destination $target -Recurse -Force
    Get-ChildItem -LiteralPath $target -Recurse -File | ForEach-Object { $_.IsReadOnly = $false }
}
$content = [IO.File]::ReadAllText($original)
$needle = 'if requiresTransportSecurity(vlessCfg.Address) {'
if (($content.Split(@($needle), [StringSplitOptions]::None)).Count -ne 2) { throw 'Patch context mismatch' }
$content = $content.Replace($needle, 'if requiresTransportSecurity(vlessCfg.Address) && !selfvpsLegacySalamander(senderSettings.StreamSettings) {')
[IO.File]::WriteAllText((Join-Path $target 'infra/conf/xray.go'), $content, [Text.UTF8Encoding]::new($false))
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'selfvps_compat.go') -Destination (Join-Path $target 'infra/conf/selfvps_compat.go') -Force
