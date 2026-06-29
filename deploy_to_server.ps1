param(
    [string]$ServerModRoot = "C:\Program Files (x86)\Steam\steamapps\common\DayZ\y\movingplatformpoc",
    [string]$MikeroBin = "C:\Program Files (x86)\Mikero\DePboTools\bin",
    [string]$ServerRoot = "C:\Program Files (x86)\Steam\steamapps\common\DayZ\DayZDiagServer",
    [string]$StartBat = "DZ_localhost+client+logmonitor.bat",
    [bool]$KillDayZProcesses = $true,
    [bool]$RelaunchServer = $true
)

$ErrorActionPreference = "Stop"

$sourceRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildScript = Join-Path $sourceRoot "build_pbo.ps1"
$builtPbo = Join-Path $sourceRoot "addons\moving_platform_poc.pbo"
$serverAddons = Join-Path $ServerModRoot "addons"

if (!(Test-Path $buildScript))
{
    throw "build_pbo.ps1 missing at: $buildScript"
}

if (!(Test-Path $serverAddons))
{
    throw "Server addons path missing: $serverAddons"
}

if ($KillDayZProcesses)
{
    $targets = @("DayZServer_x64", "DayZ_x64", "DayZDiag_x64")
    $running = Get-Process -Name $targets -ErrorAction SilentlyContinue
    if ($running)
    {
        Write-Host "Stopping DayZ processes..."
        $running | Stop-Process -Force -ErrorAction SilentlyContinue

        # Allow shutdown/handle-release window before touching PBO files.
        Wait-Process -Id $running.Id -Timeout 3 -ErrorAction SilentlyContinue
    }
}

Write-Host "Building addon PBO..."
& $buildScript -MikeroBin $MikeroBin

if (!(Test-Path $builtPbo))
{
    throw "Expected built pbo not found: $builtPbo"
}

Write-Host "Deploying moving_platform_poc.pbo to server..."
Copy-Item $builtPbo (Join-Path $serverAddons "moving_platform_poc.pbo") -Force

$stale = @(
    "standalone_moving_platform_poc.pbo",
    "standalone_moving_platform_poc.pbo.JinieJ.bisign"
)

foreach ($name in $stale)
{
    $localStale = Join-Path (Join-Path $sourceRoot "addons") $name
    if (Test-Path $localStale)
    {
        Remove-Item $localStale -Force
        Write-Host "Removed local stale package: $localStale"
    }

    $serverStale = Join-Path $serverAddons $name
    if (Test-Path $serverStale)
    {
        Remove-Item $serverStale -Force
        Write-Host "Removed server stale package: $serverStale"
    }
}

if ($RelaunchServer)
{
    $startBatPath = Join-Path $ServerRoot $StartBat
    if (!(Test-Path $startBatPath))
    {
        throw "Server start bat missing: $startBatPath"
    }

    Write-Host "Launching server via: $startBatPath"
    Start-Process -FilePath $startBatPath -WorkingDirectory $ServerRoot
}

Write-Host "Done. Check RPT for [MPF] lines."
