param(
    [Parameter(Mandatory = $true)][string]$PackageDirectory,
    [Parameter(Mandatory = $true)][string]$Version
)

$ErrorActionPreference = 'Stop'
$distRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\dist'))
$packageRoot = [System.IO.Path]::GetFullPath($PackageDirectory)
$prefix = $distRoot.TrimEnd('\') + '\'
if (-not $packageRoot.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Package directory must be within '$distRoot'."
}
if (-not (Test-Path -LiteralPath (Join-Path $packageRoot 'Draw1.exe') -PathType Leaf)) {
    throw 'Draw1.exe is missing from the portable package.'
}

$sha256 = [System.Security.Cryptography.SHA256]::Create()
$files = Get-ChildItem -LiteralPath $packageRoot -File -Recurse |
    Where-Object { $_.Name -ne 'RELEASE-MANIFEST.json' } |
    Sort-Object FullName |
    ForEach-Object {
        $stream = [System.IO.File]::OpenRead($_.FullName)
        try {
            $digest = $sha256.ComputeHash($stream)
            $hash = ([System.BitConverter]::ToString($digest)).Replace('-', '')
        }
        finally {
            $stream.Dispose()
        }
        [ordered]@{
            path = $_.FullName.Substring($packageRoot.Length + 1).Replace('\', '/')
            bytes = $_.Length
            sha256 = $hash
        }
    }
$sha256.Dispose()

$manifest = [ordered]@{
    product = 'Draw1'
    version = $Version
    platform = 'Windows x64'
    buildConfiguration = 'Release'
    demoBuild = $false
    qtVersion = '6.12.0'
    createdUtc = [DateTimeOffset]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ')
    files = @($files)
}
$json = $manifest | ConvertTo-Json -Depth 5
$path = Join-Path $packageRoot 'RELEASE-MANIFEST.json'
[System.IO.File]::WriteAllText($path, $json + "`n", [System.Text.UTF8Encoding]::new($false))
Write-Output "Created release manifest for $($files.Count) packaged files."
