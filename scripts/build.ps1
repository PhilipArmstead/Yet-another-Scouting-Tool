# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds bin\{mode}\YaST.exe. Intermediate files go to bin\{mode}\obj\app\.
# Usage: build.ps1 [relwithdebinfo|release|debug], defaulting to relwithdebinfo.

param([string]$Mode = 'relwithdebinfo')

. "$PSScriptRoot\common.ps1"

$flags = @(Get-BuildFlags $Mode 'build.ps1') # PowerShell unwraps an array of one
$outDir = Join-Path $Root "bin\$Mode"
$objDir = Join-Path $outDir 'obj\app'
New-Item -ItemType Directory -Force $objDir | Out-Null

# Mock data leaves the code that reads the game unused
if (Select-String -Quiet -Path "$Root\src\app\config.h" -Pattern '^\s*#define (MOCKS_MODE|PLAYER_BY_ID)') {
	$Warnings += '-Wno-unused', '-Wno-unused-parameter'
}

$link = @('-Wl,--gc-sections')
$optimise = @()
if ($Mode -eq 'release') {
	$optimise = @('-flto')
	$link += '-s', '-mwindows'
}
$exe = Join-Path $outDir 'YaST.exe'
$objects = Invoke-Compiler (Get-Sources 'src') (
	@('-std=c17') + $flags + '-ffunction-sections' + '-fdata-sections' + $optimise + $Warnings + $Defines + "-I$Root\src") $objDir
Invoke-Native 'clang' ($flags + $optimise + $objects + (New-ResourceObject $objDir) + @('-o', $exe) + $link + $Libraries)

Write-Output "built $exe"
