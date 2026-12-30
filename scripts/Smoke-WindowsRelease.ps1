param(
    [Parameter(Mandatory = $true)][string]$PackageDirectory,
    [Parameter(Mandatory = $true)][string]$InstallerPath,
    [Parameter(Mandatory = $true)][string]$LegacyInstallerPath,
    [switch]$VerifyOnly
)

$ErrorActionPreference = 'Stop'
$package = [System.IO.Path]::GetFullPath($PackageDirectory)
$installer = [System.IO.Path]::GetFullPath($InstallerPath)
$legacyInstaller = [System.IO.Path]::GetFullPath($LegacyInstallerPath)
$legacyInstallerHash = '5C21F8A5E0B1B7B8AEA0310ABB56D8751A4889758E239DA69DDF20370C3B32B6'
$manifestPath = Join-Path $package 'RELEASE-MANIFEST.json'
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) { throw 'Release manifest is missing.' }
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw 'Windows installer is missing.' }
if (-not (Test-Path -LiteralPath $legacyInstaller -PathType Leaf)) { throw 'The v0.6.0 upgrade fixture is missing.' }
if ((Get-FileHash -LiteralPath $legacyInstaller -Algorithm SHA256).Hash -ne $legacyInstallerHash) {
    throw 'The v0.6.0 upgrade fixture checksum differs from the reviewed installer.'
}

$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$expectedVersion = (Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\VERSION') -Raw).Trim()
if ($manifest.product -ne 'Draw1' -or $manifest.version -ne $expectedVersion -or $manifest.platform -ne 'Windows x64') {
    throw 'Release manifest identity is incorrect.'
}
if ($manifest.demoBuild -ne $false -or $manifest.qtVersion -ne '6.12.0') {
    throw 'Release manifest is not a Qt 6.12.0 non-demo build.'
}

$expected = @{}
$packagePrefix = $package.TrimEnd([System.IO.Path]::DirectorySeparatorChar) + [System.IO.Path]::DirectorySeparatorChar
foreach ($entry in $manifest.files) {
    $relative = $entry.path.Replace('/', [System.IO.Path]::DirectorySeparatorChar)
    $file = [System.IO.Path]::GetFullPath((Join-Path $package $relative))
    if (-not $file.StartsWith($packagePrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Manifest path escapes the portable folder: $($entry.path)"
    }
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Manifest file is missing: $($entry.path)" }
    $actual = Get-Item -LiteralPath $file
    if ($actual.Length -ne $entry.bytes) { throw "Manifest size differs: $($entry.path)" }
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
    if ($hash -ne $entry.sha256) { throw "Manifest checksum differs: $($entry.path)" }
    if ($expected.ContainsKey($relative)) { throw "Duplicate manifest path: $($entry.path)" }
    $expected[$relative] = $true
}
$actualFiles = Get-ChildItem -LiteralPath $package -File -Recurse |
    Where-Object { $_.Name -ne 'RELEASE-MANIFEST.json' }
if ($actualFiles.Count -ne $expected.Count) { throw 'The portable folder has files outside the release manifest.' }
Write-Output "Manifest verified: $($expected.Count) portable files."
if ($VerifyOnly) { exit 0 }

if (-not $IsWindows) { throw 'The Windows release smoke must run on Windows.' }
$installRoot = Join-Path $env:ProgramFiles 'SarkCore Systems\Draw1'
$setupKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Draw1'
$appKey = 'Software\SarkCore Systems\Draw1'
if (Test-Path -LiteralPath $installRoot) { throw 'A Draw1 install already exists in this runner; refusing to replace it.' }
$classesKey = 'Software\Classes'
$runnerRoot = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { $env:TEMP }
$profileRoot = Join-Path $runnerRoot "Draw1-release-smoke-$([guid]::NewGuid().ToString('N'))"
$oldAppData = $env:APPDATA
$oldLocalAppData = $env:LOCALAPPDATA
$registry = [Microsoft.Win32.RegistryKey]::OpenBaseKey(
    [Microsoft.Win32.RegistryHive]::LocalMachine,
    [Microsoft.Win32.RegistryView]::Registry64
)
$existingSetup = $registry.OpenSubKey($setupKey, $false)
$existingApp = $registry.OpenSubKey($appKey, $false)
if ($existingSetup) { $existingSetup.Dispose(); $registry.Dispose(); throw 'Draw1 is already registered in this runner.' }
if ($existingApp) { $existingApp.Dispose(); $registry.Dispose(); throw 'Draw1 setup state already exists in this runner.' }
$classes = $registry.OpenSubKey($classesKey, $true)
if (-not $classes) { throw 'Cannot open the 64-bit Windows classes registry.' }
$oldAssocKey = $classes.OpenSubKey('.draw1', $false)
$hadAssocKey = $null -ne $oldAssocKey
$hadDefault = $false
$oldDefault = $null
if ($oldAssocKey) {
    $hadDefault = $oldAssocKey.GetValueNames() -contains ''
    if ($hadDefault) { $oldDefault = $oldAssocKey.GetValue('') }
    $oldAssocKey.Dispose()
}
$marker = "Draw1.ReleaseSmoke.$([guid]::NewGuid().ToString('N'))"
$installed = $false
$previousDirectory = Get-Location

try {
    New-Item -ItemType Directory -Path (Join-Path $profileRoot 'roaming') -Force | Out-Null
    New-Item -ItemType Directory -Path (Join-Path $profileRoot 'local') -Force | Out-Null
    $env:APPDATA = Join-Path $profileRoot 'roaming'
    $env:LOCALAPPDATA = Join-Path $profileRoot 'local'

    $app = Join-Path $package 'Draw1.exe'
    $process = Start-Process -FilePath $app -ArgumentList '--fresh' -PassThru
    $startupVerified = $false
    try {
        $deadline = (Get-Date).AddSeconds(30)
        while ((Get-Date) -lt $deadline) {
            Start-Sleep -Milliseconds 500
            $process.Refresh()
            if ($process.HasExited) { throw "Portable Draw1 exited during startup (code $($process.ExitCode))." }
            if ($process.MainWindowTitle -match ('Draw1 v' + [regex]::Escape($expectedVersion) + '$')) {
                $startupVerified = $true
                break
            }
        }
        if (-not $startupVerified) { throw "Portable Draw1 did not show its v$expectedVersion window within 30 seconds." }
        Write-Output "Portable startup verified: $($process.MainWindowTitle)"
    }
    finally {
        $process.Refresh()
        if (-not $process.HasExited) {
            [void]$process.CloseMainWindow()
            if (-not $process.WaitForExit(5000)) { $process.Kill(); $process.WaitForExit() }
        }
        $process.Dispose()
    }

    $assoc = $classes.CreateSubKey('.draw1')
    $assoc.SetValue('', $marker, [Microsoft.Win32.RegistryValueKind]::String)
    $assoc.Dispose()

    $setup = Start-Process -FilePath $installer -ArgumentList '/S' -Wait -PassThru
    if ($setup.ExitCode -ne 0) { throw "Silent install failed (code $($setup.ExitCode))." }
    $installed = $true
    if (-not (Test-Path -LiteralPath (Join-Path $installRoot 'Draw1.exe'))) { throw 'Installed Draw1.exe is missing.' }
    if (-not (Test-Path -LiteralPath (Join-Path $installRoot 'vc_redist.x64.exe'))) { throw 'Installed Visual C++ runtime installer is missing.' }
    $displayVersion = $registry.OpenSubKey($setupKey, $false)
    if (-not $displayVersion -or $displayVersion.GetValue('DisplayVersion') -ne $expectedVersion) { throw 'Installed version registry entry is incorrect.' }
    $displayVersion.Dispose()
    $assoc = $classes.OpenSubKey('.draw1', $false)
    if (-not $assoc -or $assoc.GetValue('') -ne 'Draw1.Picture') { throw 'Installer did not register the .draw1 association.' }
    $assoc.Dispose()
    Write-Output 'Silent install verified.'

    $upgrade = Start-Process -FilePath $installer -ArgumentList '/S' -Wait -PassThru
    if ($upgrade.ExitCode -ne 0) { throw "Silent same-version upgrade failed (code $($upgrade.ExitCode))." }
    if (-not (Test-Path -LiteralPath (Join-Path $installRoot 'Draw1.exe'))) { throw 'Draw1.exe is missing after upgrade.' }
    Write-Output 'Same-version installer reinstall path verified.'

    $uninstaller = Join-Path $installRoot 'uninstall.exe'
    if (-not (Test-Path -LiteralPath $uninstaller)) { throw 'Uninstaller is missing.' }
    $remove = Start-Process -FilePath $uninstaller -ArgumentList '/S' -Wait -PassThru
    if ($remove.ExitCode -ne 0) { throw "Silent uninstall failed (code $($remove.ExitCode))." }
    $installed = $false
    if (Test-Path -LiteralPath $installRoot) { throw 'Install folder remains after uninstall.' }
    $assoc = $classes.OpenSubKey('.draw1', $false)
    if (-not $assoc -or $assoc.GetValue('') -ne $marker) { throw 'Uninstall did not restore the pre-existing .draw1 association.' }
    $assoc.Dispose()
    if ($registry.OpenSubKey($setupKey, $false)) { throw 'Uninstall registry entry remains.' }
    if ($registry.OpenSubKey($appKey, $false)) { throw 'Draw1 application registry entry remains.' }
    Write-Output 'Silent uninstall and prior association restoration verified.'

    $legacy = Start-Process -FilePath $legacyInstaller -ArgumentList '/S' -Wait -PassThru
    if ($legacy.ExitCode -ne 0) { throw "v0.6.0 silent install failed (code $($legacy.ExitCode))." }
    $installed = $true
    if (-not (Test-Path -LiteralPath (Join-Path $installRoot 'Draw1.exe'))) { throw 'v0.6.0 Draw1.exe is missing.' }
    $displayVersion = $registry.OpenSubKey($setupKey, $false)
    if (-not $displayVersion -or $displayVersion.GetValue('DisplayVersion') -ne '0.6.0') { throw 'The v0.6.0 fixture did not install as expected.' }
    $displayVersion.Dispose()
    Write-Output 'v0.6.0 baseline install verified.'

    $upgradeFromLegacy = Start-Process -FilePath $installer -ArgumentList '/S' -Wait -PassThru
    if ($upgradeFromLegacy.ExitCode -ne 0) { throw "Upgrade from v0.6.0 failed (code $($upgradeFromLegacy.ExitCode))." }
    if (-not (Test-Path -LiteralPath (Join-Path $installRoot 'Draw1.exe'))) { throw 'Draw1.exe is missing after the v0.6.0 upgrade.' }
    $displayVersion = $registry.OpenSubKey($setupKey, $false)
    if (-not $displayVersion -or $displayVersion.GetValue('DisplayVersion') -ne $expectedVersion) { throw "The upgraded version is not registered as v$expectedVersion." }
    $displayVersion.Dispose()
    Write-Output "Upgrade from v0.6.0 to v$expectedVersion verified."

    $uninstaller = Join-Path $installRoot 'uninstall.exe'
    $remove = Start-Process -FilePath $uninstaller -ArgumentList '/S' -Wait -PassThru
    if ($remove.ExitCode -ne 0) { throw "Post-upgrade silent uninstall failed (code $($remove.ExitCode))." }
    $installed = $false
    if (Test-Path -LiteralPath $installRoot) { throw 'Install folder remains after post-upgrade uninstall.' }
    $assoc = $classes.OpenSubKey('.draw1', $false)
    if ($assoc) {
        $associationAfterUpgradeRemoval = $assoc.GetValue('')
        $assoc.Dispose()
        if ($associationAfterUpgradeRemoval -eq 'Draw1.Picture') { throw 'Post-upgrade uninstall left a stale .draw1 association.' }
    }
    $legacyOpenCommand = $classes.OpenSubKey('Draw1.Picture\shell\open\command', $false)
    if ($legacyOpenCommand) { $legacyOpenCommand.Dispose(); throw 'Post-upgrade uninstall left a stale Draw1 open command.' }
    Write-Output 'Post-upgrade uninstall removed the legacy Draw1 file handler.'
}
finally {
    if ($installed) {
        $uninstaller = Join-Path $installRoot 'uninstall.exe'
        if (Test-Path -LiteralPath $uninstaller) {
            Start-Process -FilePath $uninstaller -ArgumentList '/S' -Wait -ErrorAction SilentlyContinue | Out-Null
        }
    }
    if ($hadAssocKey) {
        $assoc = $classes.CreateSubKey('.draw1')
        if ($hadDefault) { $assoc.SetValue('', $oldDefault, [Microsoft.Win32.RegistryValueKind]::String) }
        else { $assoc.DeleteValue('', $false) }
        $assoc.Dispose()
    }
    else {
        $assoc = $classes.OpenSubKey('.draw1', $true)
        if ($assoc) {
            $assoc.DeleteValue('', $false)
        $remainingValues = $assoc.GetValueNames().Count
        $remainingSubKeys = $assoc.GetSubKeyNames().Count
        $assoc.Dispose()
        if (-not $hadAssocKey -and $remainingValues -eq 0 -and $remainingSubKeys -eq 0) { $classes.DeleteSubKey('.draw1', $false) }
        }
    }
    $env:APPDATA = $oldAppData
    $env:LOCALAPPDATA = $oldLocalAppData
    Set-Location $previousDirectory
    $classes.Dispose()
    $registry.Dispose()
    $resolvedRunner = [System.IO.Path]::GetFullPath($runnerRoot).TrimEnd('\') + '\'
    $resolvedProfile = [System.IO.Path]::GetFullPath($profileRoot)
    if ($resolvedProfile.StartsWith($resolvedRunner, [System.StringComparison]::OrdinalIgnoreCase)) {
        Remove-Item -LiteralPath $resolvedProfile -Recurse -Force -ErrorAction SilentlyContinue
    }
}
