param(
    [ValidateSet('enable-unpacked','enable-packed','status')]
    [string]$Mode = 'status',
    [string]$ModRoot = "C:\Program Files (x86)\Steam\steamapps\common\DayZ\y\movingplatformpoc"
)

$ErrorActionPreference = 'Stop'

$addons = Join-Path $ModRoot 'addons'
$pbo = Join-Path $addons 'moving_platform_poc.pbo'
$pboDisabled = Join-Path $addons 'moving_platform_poc.pbo.disabled'
$bisign = Join-Path $addons 'moving_platform_poc.pbo.JinieJ.bisign'
$bisignDisabled = Join-Path $addons 'moving_platform_poc.pbo.JinieJ.bisign.disabled'
$srcDir = Join-Path $addons 'moving_platform_poc'

function Show-Status {
    Write-Host "ModRoot: $ModRoot"
    Write-Host "Source dir exists: $([bool](Test-Path $srcDir))"
    Write-Host "Packed pbo present: $([bool](Test-Path $pbo))"
    Write-Host "Packed pbo disabled file present: $([bool](Test-Path $pboDisabled))"
    Write-Host "Bisign present: $([bool](Test-Path $bisign))"
    Write-Host "Bisign disabled file present: $([bool](Test-Path $bisignDisabled))"
}

if (!(Test-Path $addons)) {
    throw "Addons path not found: $addons"
}

switch ($Mode) {
    'status' {
        Show-Status
    }
    'enable-unpacked' {
        if (!(Test-Path $srcDir)) {
            throw "Unpacked source folder missing: $srcDir"
        }

        if (Test-Path $pbo) {
            Rename-Item -Path $pbo -NewName (Split-Path $pboDisabled -Leaf) -Force
            Write-Host "Disabled packed pbo: $pbo -> $pboDisabled"
        }

        if (Test-Path $bisign) {
            Rename-Item -Path $bisign -NewName (Split-Path $bisignDisabled -Leaf) -Force
            Write-Host "Disabled bisign: $bisign -> $bisignDisabled"
        }

        Show-Status
    }
    'enable-packed' {
        if (Test-Path $pboDisabled) {
            Rename-Item -Path $pboDisabled -NewName (Split-Path $pbo -Leaf) -Force
            Write-Host "Re-enabled packed pbo: $pboDisabled -> $pbo"
        }

        if (Test-Path $bisignDisabled) {
            Rename-Item -Path $bisignDisabled -NewName (Split-Path $bisign -Leaf) -Force
            Write-Host "Re-enabled bisign: $bisignDisabled -> $bisign"
        }

        Show-Status
    }
    default {
        throw "Unsupported mode: $Mode"
    }
}
