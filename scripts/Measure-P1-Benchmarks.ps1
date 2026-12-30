param(
    [string]$QtDir = $(if ($env:DRAW1_QT_DIR) { $env:DRAW1_QT_DIR } else { 'D:\QT\6.12.0\msvc2022_64' }),
    [string]$OutputDirectory = (Join-Path (Split-Path -Parent $PSScriptRoot) 'docs\verification\performance')
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot 'build\windows-tests\Release'
$names = @('fluid_benchmark', 'fluid_work_benchmark', 'scratch_benchmark')
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
$oldPath = $env:PATH
$env:PATH = "$QtDir\bin;$env:PATH"
$cpuName = (Get-CimInstance Win32_Processor | Select-Object -First 1 -ExpandProperty Name)
$gpuNames = (Get-CimInstance Win32_VideoController | ForEach-Object { $_.Name }) -join '; '
$totalRamGiB = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 2)
$machine = "CPU=$cpuName`nRAM_GiB=$totalRamGiB`nGPU_adapters=$gpuNames`nGPU_workload=none (these three benchmarks run CPU and scratch I/O code only)"
$summary = [System.Collections.Generic.List[string]]::new()
$summary.Add($machine)
foreach ($name in $names) {
    $exe = Join-Path $buildDir "$name.exe"
    if (-not (Test-Path -LiteralPath $exe)) { throw "Missing $exe. Build target $name first." }
    $stdout = Join-Path $OutputDirectory "$name.stdout.txt"
    $stderr = Join-Path $OutputDirectory "$name.stderr.txt"
    $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()
    $process = Start-Process -FilePath $exe -WorkingDirectory $projectRoot -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $cpuSamples = [System.Collections.Generic.List[double]]::new()
    $memorySamples = [System.Collections.Generic.List[long]]::new()
    while ($true) {
        $process.Refresh()
        if ($process.HasExited) { break }
        try {
            $cpuSamples.Add($process.TotalProcessorTime.TotalSeconds)
            $memorySamples.Add($process.WorkingSet64)
        } catch { }
        Start-Sleep -Milliseconds 100
    }
    $stopwatch.Stop()
    $process.WaitForExit()
    $cpuSeconds = $process.TotalProcessorTime.TotalSeconds
    $coreCount = [Environment]::ProcessorCount
    $cpuPercent = if ($stopwatch.Elapsed.TotalSeconds -gt 0) { [math]::Round(100 * $cpuSeconds / ($stopwatch.Elapsed.TotalSeconds * $coreCount), 1) } else { 0 }
    $peakBytes = [math]::Max([double]$process.PeakWorkingSet64, [double](($memorySamples | Measure-Object -Maximum).Maximum))
    $result = "$name exit=$($process.ExitCode) elapsed_s=$([math]::Round($stopwatch.Elapsed.TotalSeconds,3)) avg_cpu_percent_of_all_logical_processors=$cpuPercent peak_working_set_mib=$([math]::Round($peakBytes / 1MB,1))"
    $summary.Add($result)
    $summary.Add((Get-Content -LiteralPath $stdout -Raw).Trim())
    if ($process.ExitCode -ne 0) { throw "$name failed; see $stderr and $stdout" }
}
$env:PATH = $oldPath
$report = Join-Path $OutputDirectory 'environment-and-summary.txt'
$summary | Set-Content -LiteralPath $report -Encoding utf8
Get-Content -LiteralPath $report
