# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the tests into bin\{mode}\ and runs them.
# Usage: test.ps1 [relwithdebinfo|release|debug], defaulting to relwithdebinfo.

param([string]$Mode = 'relwithdebinfo')

. "$PSScriptRoot\common.ps1"

$flags = Get-BuildFlags $Mode 'test.ps1'
$outDir = Join-Path $Root "bin\$Mode"
$objDir = Join-Path $outDir 'obj\test'
New-Item -ItemType Directory -Force $objDir | Out-Null
$compile = @('-std=c17') + $flags + $Warnings + $Defines + "-I$Root\src"

# What every native window needs
$window = @(
	'app\player-snapshot.c', 'app\helpers\formatter.c', 'app\helpers\icons.c', 'app\helpers\ratings.c',
	'app\ui\canvas.c', 'app\ui\native-window.c', 'app\ui\tips.c', 'core\logger.c', 'platform\windows.c'
)
# Each test in tests\ and the code it covers.
$tests = [ordered]@{
	'ratings' = @('app\helpers\ratings.c')
	'development' = @('app\helpers\development.c')
	'interest' = @('app\helpers\interest.c')
	'text' = @('app\helpers\text.c')
	'player' = @('app\player.c', 'app\injury-names.c', 'app\helpers\game.c', 'app\helpers\ratings.c')
	'favourites' = @(
		'app\favourites.c', 'app\player-snapshot.c', 'app\helpers\date.c', 'core\logger.c', 'platform\windows.c'
	)
	'options' = @('app\options.c', 'app\helpers\formatter.c', 'core\logger.c', 'platform\windows.c')
	'cache' = @( # tests\cache.c includes cache.c itself
		'app\injury-names.c', 'app\helpers\formatter.c', 'app\helpers\ratings.c', 'core\logger.c',
		'platform\windows.c'
	)
	'player-info' = $window + 'app\ui\player-info.c'
	'squad-depth' = $window + 'app\ui\squad-depth.c' + 'app\ui\button.c' + 'app\ui\toggle.c'
	'best-eleven' = $window + 'app\ui\best-eleven.c' + 'app\ui\button.c' + 'app\ui\dropdown.c' +
		'app\ui\entry.c' + 'app\ui\spinner.c' + 'app\ui\toggle.c' + 'app\injury-names.c'
	# The main window needs all of the app, and its test includes player-search.c itself
	'player-search' = @(Get-Sources 'src' | ForEach-Object { $_.Substring("$Root\src\".Length) } |
		Where-Object { @('main.c', 'app\ui\player-search.c') -notcontains $_ })
}
$sources = @($tests.Keys | ForEach-Object { "$Root\tests\$_.c" }) +
	@($tests.Values | ForEach-Object { $_ } | Sort-Object -Unique | ForEach-Object { "$Root\src\$_" })
$null = Invoke-Compiler $sources $compile $objDir
$resources = New-ResourceObject $objDir
$failed = @()
foreach ($name in $tests.Keys) {
	$exe = Join-Path $outDir "$name-test.exe"
	$objects = @("tests-$name.o") + @($tests[$name] | ForEach-Object { "src-$_" -replace '\\', '-' -replace '\.c$', '.o' })
	Invoke-Native 'clang' (@($objects | ForEach-Object { Join-Path $objDir $_ }) + $resources + @('-o', $exe) + $Libraries)
	& $exe
	$passed = $LASTEXITCODE -eq 0
	Write-Output "$name $(if ($passed) { 'passed' } else { 'FAILED' })"
	if (-not $passed) {
		$failed += $name
	}
}
if ($failed) {
	throw "test: failed: $($failed -join ', ')"
}
