param(
    [string]$MikeroBin = "C:\Program Files (x86)\Mikero\DePboTools\bin"
)

$ErrorActionPreference = "Stop"

$modRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$addonSrc = Join-Path $modRoot "addons\moving_platform_poc"
$outputPbo = Join-Path $modRoot "addons\moving_platform_poc.pbo"

$makePboExe = Join-Path $MikeroBin "MakePbo.exe"
if (!(Test-Path $makePboExe))
{
    throw "MakePbo.exe not found at: $makePboExe"
}

if (!(Test-Path $addonSrc))
{
    throw "Addon source folder missing: $addonSrc"
}

if (Test-Path $outputPbo)
{
    $removed = $false
    for ($i = 0; $i -lt 15; $i++)
    {
        try
        {
            Remove-Item $outputPbo -Force
            $removed = $true
            break
        }
        catch
        {
            if ($i -eq 14)
            {
                throw
            }

            [System.Threading.Thread]::Sleep(300)
        }
    }

    if (-not $removed -and (Test-Path $outputPbo))
    {
        throw "Failed to remove existing output PBO after retries: $outputPbo"
    }
}

Write-Host "Packing addon source: $addonSrc"

# Proven fast path on this machine: execute through cmd and pipe one newline.
$makePboCmd = '"{0}" "{1}" "{2}"' -f $makePboExe, $addonSrc, $outputPbo
cmd.exe /d /c "echo.|$makePboCmd"

if ($LASTEXITCODE -ne 0)
{
    throw "MakePbo failed with exit code $LASTEXITCODE"
}

Write-Host "Created PBO: $outputPbo"
