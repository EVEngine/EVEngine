#!/usr/bin/env pwsh
<#
.SYNOPSIS
  Launch an EVEngine example and capture a real rendered frame to PNG.

.DESCRIPTION
  Runs a prebuilt `eve.exe` (see -Eve) with a temporary root composed from
  src/scripts/load.nut and scripts/capture_root.nut. The capture hook runs inside the repository standard
  load.nut, waits N frames for the scene to settle, then calls
  `gfx.saveFramePng()` so the engine itself writes the last presented frame
  from the swapchain readback. If the engine-side capture does not produce a
  PNG, the script fails and preserves the previous output.

.EXAMPLE
  ./scripts/capture_example.ps1 -Example weather -Out docs/images/weather.png -Frames 240
.PARAMETER Example
  Name of an example directory under examples/ (must contain main.nut).
.PARAMETER Out
  Absolute or repo-relative output PNG path. Default: docs/images/<Example>.png
.PARAMETER Frames
  Number of frames to run before capturing (default 180, ~3s at 60fps).
.PARAMETER WaitSec
  Extra seconds to wait for the process to finish after capture (default 15).
.PARAMETER KeepLogs
  Keep the eve stdout/stderr logs in $env:TEMP for debugging (default off).
.PARAMETER Setup
  Optional script run after normal initialization to select a reproducible scene preset.
.PARAMETER Eve
  Path to eve.exe. Defaults to $env:EVE or this checkout's build/win32-debug binary.
.PARAMETER Game
  Explicit game directory instead of an examples/ name; useful for generated test fixtures.
#>
param(
    [Parameter(Mandatory = $true, ParameterSetName = "Example")][string]$Example,
    [Parameter(Mandatory = $true, ParameterSetName = "Game")][string]$Game,
    [string]$Out,
    [int]$Frames = 180,
    [int]$WaitSec = 15,
    [switch]$KeepLogs,
    [string]$Eve,
    [string]$Setup
)

$ErrorActionPreference = "Stop"
$arguments = @((Join-Path $PSScriptRoot "capture_example.py"), "--frames", "$Frames", "--wait-seconds", "$WaitSec")
if ($Game) { $arguments += @("--game", $Game) } else { $arguments += @("--example", $Example) }
if ($Out) { $arguments += @("--out", $Out) }
if ($Eve) { $arguments += @("--eve", $Eve) }
if ($Setup) { $arguments += @("--setup", $Setup) }
if ($KeepLogs) { $arguments += "--keep-logs" }
& python3 @arguments
if ($LASTEXITCODE -ne 0) { throw "Engine frame capture failed (exit $LASTEXITCODE)" }
