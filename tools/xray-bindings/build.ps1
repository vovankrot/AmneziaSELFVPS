param(
    [string]$Compiler = (Get-Command gcc.exe -ErrorAction Stop).Source
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$output = Join-Path $repo 'deploy/prebuilt-selfvps/windows/x64/amnezia_xray.dll'
$env:GOTOOLCHAIN = 'go1.27.3'
$env:GOPATH = Join-Path $repo '.local/go-path'
$env:GOMODCACHE = Join-Path $repo '.local/go-mod'
$env:GOCACHE = Join-Path $repo '.local/go-build-cache'
$env:GOOS = 'windows'
$env:GOARCH = 'amd64'
$env:CGO_ENABLED = '1'
$env:CC = $Compiler
& (Join-Path $PSScriptRoot '../xray-core-compat/prepare.ps1')
Push-Location $PSScriptRoot
try {
    go test ./...
    if ($LASTEXITCODE -ne 0) { throw 'Xray binding regression tests failed' }
    go build -mod=readonly -trimpath -buildvcs=false -buildmode=c-shared '-ldflags=-w -s' -o $output .
    if ($LASTEXITCODE -ne 0) { throw 'Xray binding build failed' }
    Remove-Item -LiteralPath ([IO.Path]::ChangeExtension($output, '.h')) -ErrorAction SilentlyContinue
    Write-Host "Built $output. Review its hash and update the release manifest before packaging."
} finally { Pop-Location }
