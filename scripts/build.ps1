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

# What the windows that still use GTK load: their layouts, styles, icons and flags.
$files = Get-ChildItem -Path "$Root\layouts\*", "$Root\assets\icons\*", "$Root\assets\flags\*" -File |
	ForEach-Object { "<file>$($_.FullName.Substring($Root.Length + 1) -replace '\\', '/')</file>" }
$xml = Join-Path $objDir 'resources.gresource.xml'
$gtkResources = Join-Path $objDir 'resources.c'
Set-Content -Encoding Ascii -Path $xml -Value (@('<gresources><gresource prefix="/com/philarmstead/yast">') +
	$files +
	'<file alias="icons/scalable/apps/com.philarmstead.yast.svg">assets/branding/yast.svg</file>' +
	'</gresource></gresources>')
Invoke-Native 'glib-compile-resources' @("--target=$gtkResources", "--sourcedir=$Root", '--generate-source', $xml)
$gtkObject = Join-Path $objDir 'resources.o'
$gtkFlags = Get-GtkFlags '--cflags'
Invoke-Native 'clang' (@('-c', $gtkResources, '-o', $gtkObject) + $gtkFlags)

# No --gc-sections: GTK finds the BUILDER_CALLBACK functions by name, so nothing seems to use them.
$link = @()
$optimise = @()
if ($Mode -eq 'release') {
	$optimise = @('-flto')
	$link = @('-s', '-mwindows')
}
$exe = Join-Path $outDir 'YaST.exe'
$objects = Invoke-Compiler (Get-Sources 'src') (
	@('-std=c17') + $flags + $optimise + $Warnings + $Defines + "-I$Root\src" + $gtkFlags) $objDir
Invoke-Native 'clang' ($flags + $optimise + $objects + $gtkObject + (New-ResourceObject $objDir) + @('-o', $exe) + $link +
	(Get-GtkFlags '--libs') + $Libraries)

Write-Output "built $exe"
