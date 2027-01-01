$ErrorActionPreference = 'Stop'
$version = 'v1.260327.1-0.20261222153708-cb0b20ee851d'
$source = Join-Path $env:GOMODCACHE "github.com/xtls/xray-core@$version"
$target = Join-Path $PSScriptRoot 'core/26.12.22'
$original = Join-Path $source 'infra/conf/xray.go'
if (!(Test-Path -LiteralPath $original)) {
    go mod download "github.com/xtls/xray-core@$version"
    if ($LASTEXITCODE -ne 0) { throw 'Pinned Xray source download failed' }
}
if ((Get-FileHash -LiteralPath $original).Hash -ne 'E9FB4EDD67BA925603514F46EFED964E1053A69C695D2B3F8CAE93D7C684B492') {
    throw 'Unexpected Xray source; refusing to apply compatibility patch'
}
if (!(Test-Path (Join-Path $target 'go.mod'))) {
    New-Item -ItemType Directory -Force $target | Out-Null
    Copy-Item -Path "$source/*" -Destination $target -Recurse -Force
    Get-ChildItem -LiteralPath $target -Recurse -File | ForEach-Object { $_.IsReadOnly = $false }
}
$content = [IO.File]::ReadAllText($original)
$needle = 'if requiresTransportSecurity(&vlessCfg.Address) {'
if (($content.Split(@($needle), [StringSplitOptions]::None)).Count -ne 2) { throw 'Patch context mismatch' }
$content = $content.Replace($needle, 'if requiresTransportSecurity(&vlessCfg.Address) && !selfvpsLegacySalamander(senderSettings.StreamSettings) {')
$loader = 'rawConfig, err := outboundConfigLoader.LoadWithID(settings, c.Protocol)'
if (($content.Split(@($loader), [StringSplitOptions]::None)).Count -ne 2) { throw 'Outbound loader context mismatch' }
$content = $content.Replace($loader, "settings = selfvpsOutboundSettings(settings, c.Protocol)`n`t$loader")
$utf8 = [Text.UTF8Encoding]::new($false)
foreach ($file in @{
    'xray.go' = $content
    'selfvps_compat.go' = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'selfvps_compat.go'))
}.GetEnumerator()) {
    $patched = Join-Path $target "infra/conf/$($file.Key)"
    if (!(Test-Path -LiteralPath $patched) -or [IO.File]::ReadAllText($patched) -cne $file.Value) {
        [IO.File]::WriteAllText($patched, $file.Value, $utf8)
    }
}
