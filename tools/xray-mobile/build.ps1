param(
    [string]$AndroidSdk = 'C:/android-sdk',
    [string]$AndroidNdk = 'C:/android-sdk/ndk/27.2.12479018',
    [string]$JavaHome = 'C:/Program Files/Java/jdk-21'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$env:GOTOOLCHAIN = 'go1.27.3'
$env:GOPATH = Join-Path $repo '.local/go-path'
$env:GOMODCACHE = Join-Path $repo '.local/go-mod'
$env:GOCACHE = Join-Path $repo '.local/go-build-cache'
$env:ANDROID_HOME = $AndroidSdk
$env:ANDROID_NDK_HOME = $AndroidNdk
$env:JAVA_HOME = $JavaHome
$env:PATH = "$env:GOPATH/bin;$JavaHome/bin;$env:PATH"
& (Join-Path $PSScriptRoot '../xray-core-compat/prepare.ps1')
Push-Location $PSScriptRoot
try {
    go test ./xray
    if ($LASTEXITCODE -ne 0) { throw 'Mobile Xray compatibility tests failed' }
    go install golang.org/x/mobile/cmd/gomobile
    if ($LASTEXITCODE -ne 0) { throw 'gomobile setup failed' }
    go install golang.org/x/mobile/cmd/gobind
    if ($LASTEXITCODE -ne 0) { throw 'gobind setup failed' }
    # Reuse the audited geodata snapshot; dependency builds do not fetch floating assets.
    $archive = Join-Path $repo 'client/3rd-prebuilt/3rd-prebuilt/xray/android/libxray.aar'
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::OpenRead($archive)
    try {
        foreach ($entry in $zip.Entries) {
            if ($entry.FullName.StartsWith('assets/') -and $entry.Name) {
                $target = Join-Path $PSScriptRoot $entry.FullName
                New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
                [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
            }
        }
    } finally { $zip.Dispose() }
    $output = Join-Path $repo 'deploy/prebuilt-selfvps/android/libxray.aar'
    & (Join-Path $env:GOPATH 'bin/gomobile.exe') bind -target android -androidapi 24 `
        '-javapkg=org.amnezia.vpn.protocol.xray' -o $output `
        '-ldflags=-w -s -buildid= -checklinkname=0 -extldflags=-Wl,-z,max-page-size=16384' -trimpath
    if ($LASTEXITCODE -ne 0) { throw 'Mobile Xray AAR build failed' }
    Write-Host "Built $output. Review its hash and update the release manifest before packaging."
} finally { Pop-Location }
