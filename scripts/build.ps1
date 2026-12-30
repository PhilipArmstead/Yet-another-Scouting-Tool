# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds bin\YaST.exe. Intermediate files go to bin\obj\app\.
# Usage: build.ps1 [release], which is the only mode.

param([ValidateSet('release')][string]$Mode = 'release')

. "$PSScriptRoot\common.ps1"

$objDir = Join-Path $OutDir 'obj\app'
New-Item -ItemType Directory -Force $objDir | Out-Null

# Mock data leaves the code that reads the game unused
if (Select-String -Quiet -Path "$Root\src\app\config.h" -Pattern '^\s*#define (MOCKS_MODE|PLAYER_BY_ID)') {
	$Warnings += '-Wno-unused', '-Wno-unused-parameter'
}

$flags = $Optimise + '-flto'
$link = @('-Wl,--gc-sections', '-s', '-mwindows')
$exe = Join-Path $OutDir 'YaST.exe'
$objects = Invoke-Compiler (Get-Sources 'src') (
	@('-std=c17') + $flags + '-ffunction-sections' + '-fdata-sections' + $Warnings + $Defines + "-I$Root\src") $objDir
Invoke-Native 'clang' ($flags + $objects + (New-ResourceObject $objDir) + @('-o', $exe) + $link + $Libraries)

Write-Output "built $exe"
