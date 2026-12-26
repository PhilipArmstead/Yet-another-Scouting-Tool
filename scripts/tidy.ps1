# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs clang-tidy over src\ and tests\, or over just the files given.
# MSYS2's CLANG64 has no clang-tidy, so this uses the first one on PATH, pointed at CLANG64's
# MinGW headers.
# Usage: tidy.ps1 [file...]

param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Files)

. "$PSScriptRoot\common.ps1"

if (-not $Files) {
	$Files = (Get-Sources 'src') + (Get-Sources 'tests')
}
Invoke-Native 'clang-tidy' (@('--quiet') + $Files + @(
	'--', '-std=c17', '--target=x86_64-w64-windows-gnu', "--sysroot=$Clang64", "-I$Root\src"
) + $Defines + (Get-GtkFlags '--cflags'))
