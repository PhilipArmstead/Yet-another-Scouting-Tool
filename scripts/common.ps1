# SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Shared by the build, test and check scripts: dot-source it.
#   . "$PSScriptRoot\common.ps1"

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot

# The MSYS2 CLANG64 toolchain goes first, ahead of any other clang (e.g. an MSVC-targeting LLVM).
# shortcut: assumes MSYS2's default install location, derive it if someone installs it elsewhere.
$Clang64 = 'C:\msys64\clang64'
$env:PATH = "$Clang64\bin;$env:PATH"
# Or a PKG_CONFIG_PATH set for another MSYS2 environment would bring in its GTK
$env:PKG_CONFIG_PATH = ''
$env:PKG_CONFIG_LIBDIR = "$Clang64\lib\pkgconfig;$Clang64\share\pkgconfig"

$Warnings = @(
	'-Wall', '-Werror', '-Wextra', '-Wpedantic', '-Wshadow', '-Wstrict-prototypes',
	'-Wmissing-prototypes', '-Wconversion', '-Wno-sign-conversion', '-Wno-missing-field-initializers'
)
$Defines = @(
	'-DUNICODE', '-D_UNICODE', '-DWIN32_LEAN_AND_MEAN', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00',
	'-DARCH_WIN'
)
$Libraries = @(
	'-luser32', '-lgdi32', '-lcomctl32', '-ldwmapi', '-ld2d1', '-ldwrite', '-lwindowscodecs', '-lole32', '-luuid', '-lnormaliz'
)

# The compiler flags of a build mode; exits with a usage message for an unknown one.
function Get-BuildFlags([string]$Mode, [string]$Script) {
	switch ($Mode) {
		'relwithdebinfo' { return @('-O3', '-g') }
		'release' { return @('-O3') }
		'debug' { return @('-O0', '-g', '-DDEBUG') }
	}
	[Console]::Error.WriteLine("usage: $Script [relwithdebinfo|release|debug]")
	exit 2
}

# Every .c file under the directory (relative to the repository root), bar the other platforms' code.
function Get-Sources([string]$Directory) {
	return @(Get-ChildItem -Path (Join-Path $Root $Directory) -Recurse -Filter '*.c' |
		Where-Object { @('linux.c', 'macos.c') -notcontains $_.Name } |
		ForEach-Object { $_.FullName })
}

# GTK's flags ('--cflags' or '--libs'), needed until every window is native. Its headers count as
# system headers, so that our warnings do not apply to them.
function Get-GtkFlags([string]$Kind) {
	$flags = (Invoke-Native 'pkg-config' @($Kind, 'gtk4')) -split '\s+' | Where-Object { $_ }
	return @($flags | ForEach-Object { $_ -replace '^-I', '-isystem' })
}

# Compiles the icon, manifest and flags into an object to link, and returns its path.
function New-ResourceObject([string]$ObjDir) {
	$assets = Join-Path $Root 'assets'
	$lines = @(
		"1 ICON `"$assets\branding\yast.ico`""
		"1 24 `"$Root\src\app.manifest`""
	)
	$lines += Get-ChildItem -Path "$assets\flags" -Filter '*.png' |
		ForEach-Object { "FLAG_$($_.BaseName) RCDATA `"$($_.FullName)`"" }
	$script = Join-Path $ObjDir 'yast.rc'
	Set-Content -Encoding Ascii -Path $script -Value ($lines -replace '\\', '/')
	$object = Join-Path $ObjDir 'yast.res.o'
	Invoke-Native 'llvm-windres' @('-O', 'coff', '-i', $script, '-o', $object)
	return $object
}

# Compiles the sources, one per processor at a time, and returns the paths of their objects.
function Invoke-Compiler([string[]]$Sources, [string[]]$Flags, [string]$ObjDir) {
	$options = Join-Path $ObjDir 'flags.rsp'
	Set-Content -Encoding Ascii -Path $options -Value ($Flags | ForEach-Object { "`"$($_ -replace '\\', '/')`"" })
	$running = New-Object System.Collections.ArrayList
	$objects = @()
	$failed = 0
	foreach ($source in $Sources) {
		while ($running.Count -ge [Environment]::ProcessorCount) {
			$done = @($running | Where-Object { $_.HasExited })
			foreach ($process in $done) {
				$failed += [int]($process.ExitCode -ne 0)
				$running.Remove($process)
			}
			if (-not $done) {
				Start-Sleep -Milliseconds 20
			}
		}
		$name = $source.Substring($Root.Length + 1) -replace '[\\/]', '-' -replace '\.c$', '.o'
		$object = Join-Path $ObjDir $name
		$process = Start-Process 'clang' -NoNewWindow -PassThru -ArgumentList (
			"`"@$options`"", '-c', "`"$source`"", '-o', "`"$object`"")
		$null = $process.Handle # without this, Windows PowerShell loses the exit code
		$null = $running.Add($process)
		$objects += $object
	}
	foreach ($process in $running) {
		$process.WaitForExit()
		$failed += [int]($process.ExitCode -ne 0)
	}
	if ($failed) {
		throw "clang failed on $failed file(s)"
	}
	return $objects
}

# Runs a native program, failing the script if it fails. Its stderr is not turned into errors:
# Windows PowerShell does that when its own output is redirected, as in git hooks.
function Invoke-Native([string]$Command, [string[]]$Arguments) {
	$preference = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try {
		& $Command @Arguments
	} finally {
		$ErrorActionPreference = $preference
	}
	if ($LASTEXITCODE -ne 0) {
		throw "$Command failed with exit code $LASTEXITCODE"
	}
}
