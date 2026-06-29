param(
    [switch]$Apply,
    [string]$DayzRoot = "C:\Program Files (x86)\Steam\steamapps\common\DayZ",
    [string]$DevModSource = "P:\y\movingplatformpoc\addons\moving_platform_poc"
)

$ErrorActionPreference = "Stop"

$canonicalLink = Join-Path $DayzRoot "MovingPlatformPOC"
$legacyModLink = Join-Path $DayzRoot "@MovingPlatformPOC"

Write-Host "DayZ root: $DayzRoot"
Write-Host "Canonical debug link: $canonicalLink"
Write-Host "Expected target: $DevModSource"
Write-Host ""

function Resolve-NormalizedPath($path)
{
    $resolved = [System.IO.Path]::GetFullPath($path)
    $root = [System.IO.Path]::GetPathRoot($resolved)
    $current = $root
    $remainder = $resolved.Substring($root.Length).TrimStart('\')

    if ($remainder.Length -eq 0)
    {
        return $resolved.TrimEnd('\')
    }

    foreach ($part in ($remainder -split '\\'))
    {
        $candidate = Join-Path $current $part
        if (Test-Path -LiteralPath $candidate)
        {
            $item = Get-Item -LiteralPath $candidate -Force
            if ($item.Attributes.ToString().Contains("ReparsePoint") -and $item.Target)
            {
                $current = Resolve-NormalizedPath ([System.IO.Path]::GetFullPath("$($item.Target)"))
                continue
            }
        }

        $current = $candidate
    }

    return [System.IO.Path]::GetFullPath($current).TrimEnd('\')
}

function Show-Link($path)
{
    if (!(Test-Path $path))
    {
        Write-Host "MISSING: $path"
        return
    }

    $item = Get-Item $path -Force
    Write-Host "EXISTS: $path"
    Write-Host "  Attributes: $($item.Attributes)"
    Write-Host "  LinkType: $($item.LinkType)"
    if ($item.Target)
    {
        Write-Host "  Target: $($item.Target)"
    }
}

Show-Link $canonicalLink
Show-Link $legacyModLink
Write-Host ""

if (!(Test-Path $DevModSource))
{
    throw "Expected dev source path not found: $DevModSource"
}

$canonicalOk = $false
if (Test-Path $canonicalLink)
{
    $item = Get-Item $canonicalLink -Force
    $resolvedExpectedTarget = Resolve-NormalizedPath $DevModSource
    $resolvedActualTarget = Resolve-NormalizedPath $canonicalLink
    if ($item.Attributes.ToString().Contains("ReparsePoint") -and $resolvedActualTarget -eq $resolvedExpectedTarget)
    {
        $canonicalOk = $true
    }
}

if ($canonicalOk)
{
    Write-Host "STATUS: Canonical MovingPlatformPOC junction is correct."
}
else
{
        Write-Host "STATUS: Canonical MovingPlatformPOC junction is NOT correct."
        if ($Apply)
        {
            if (Test-Path $canonicalLink)
            {
                cmd /c "rmdir `"$canonicalLink`"" | Out-Null
                if (Test-Path $canonicalLink)
                {
                    throw "Failed to remove existing junction: $canonicalLink"
                }

                Write-Host "Removed existing path: $canonicalLink"
            }

            cmd /c "mklink /J `"$canonicalLink`" `"$DevModSource`"" | Out-Null
            Write-Host "Created junction: $canonicalLink -> $DevModSource"
        }
        else
        {
            Write-Host "Run with -Apply to fix it automatically."
        }
}

Write-Host ""
Write-Host "For Z-badge/recompile, edit from this path in VS Code:"
Write-Host "  $canonicalLink\scripts\4_World\MPF_PlatformSimulation.c"
Write-Host "  $canonicalLink\scripts\5_Mission\MovingPlatformController.c"
