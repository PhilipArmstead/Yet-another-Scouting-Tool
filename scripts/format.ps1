# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Formats src\ and tests\ in place. With --check, changes nothing and fails on unformatted files.
# Usage: format.ps1 [--check]

. "$PSScriptRoot\common.ps1"

# Not a param(): 'powershell -File' never fills one from --check, which would then format in place
switch ("$args") {
	'' { $mode = @('-i') }
	'--check' { $mode = @('--dry-run', '--Werror') }
	default {
		[Console]::Error.WriteLine('usage: format.ps1 [--check]')
		exit 2
	}
}

$files = Get-ChildItem -Path "$Root\src", "$Root\tests" -Recurse -Include '*.c', '*.h' |
	ForEach-Object { $_.FullName }
Invoke-Native 'clang-format' ($mode + $files)
