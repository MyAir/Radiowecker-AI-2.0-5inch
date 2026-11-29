<#
.SYNOPSIS
    PlatformIO build/upload/monitor helper for Radiowecker-AI-2.0

.DESCRIPTION
    Wraps pio.exe with the correct full path, handles COM-port kill before USB
    upload, and exits with pio's exit code so the caller can detect failures.

    The script can be launched even when the system-wide PowerShell execution
    policy is "Restricted", by invoking it as:
        powershell -ExecutionPolicy Bypass -File .\.claude\tools\build.ps1 ...

.PARAMETER Target
    PIO target: run (default), upload, uploadfs, monitor, clean

.PARAMETER Environment
    PIO environment: matouch5 (default, USB)
    (Renamed from -Env to avoid shadowing the built-in $Env: provider.)

.PARAMETER LogFile
    Optional path to also write pio output to (in addition to the console).
    Useful for scripted/CI use and for grep-friendly inspection afterwards.
    Example: -LogFile build_out.txt

.EXAMPLE
    # Build only (output to console)
    .\.claude\tools\build.ps1

.EXAMPLE
    # Build, also tee to build_out.txt
    .\.claude\tools\build.ps1 -LogFile build_out.txt

.EXAMPLE
    # USB upload (kills running monitor first)
    .\.claude\tools\build.ps1 -Target upload

.EXAMPLE
    # Serial monitor
    .\.claude\tools\build.ps1 -Target monitor
#>
param(
    [ValidateSet("run","upload","uploadfs","monitor","clean")]
    [string]$Target = "run",

    [ValidateSet("matouch5","matouch5_ota","matouch5_legacy","matouch5_legacy_ota")]
    [string]$Environment = "matouch5",

    [string]$LogFile = "",

    # Overrides upload_port, e.g. the device IP for OTA when mDNS fails
    [string]$UploadPort = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

# ── Locate pio.exe ────────────────────────────────────────────────────────────
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"
if (-not (Test-Path $pio)) {
    Write-Error "pio.exe not found at: $pio"
    exit 1
}

# esptool's progress bar prints Unicode block characters; with stdout redirected
# Python falls back to cp1252 and crashes (upload hangs). Force UTF-8.
$env:PYTHONUTF8 = "1"
$env:PYTHONIOENCODING = "utf-8"
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)

# ── Project root = two levels up from this script ────────────────────────────
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Push-Location $root

try {
    # ── Stop running serial monitors (by PID) before USB upload ───────────────
    # The monitor is launched as platformio.exe/pio.exe + python.exe, so match on
    # the command line instead of killing pio.exe by image name.
    # OTA uploads do not touch the COM port, so only stop monitors for USB uploads
    if ($Target -in @("upload", "uploadfs") -and $Environment -notmatch '_ota$') {
        $monitors = Get-CimInstance Win32_Process |
            Where-Object { $_.ProcessId -ne $PID -and $_.CommandLine -match 'device\s+monitor|-t\s+monitor' }
        foreach ($m in $monitors) {
            Write-Host "[build.ps1] Stopping monitor PID $($m.ProcessId) ($($m.Name))" -ForegroundColor DarkYellow
            Stop-Process -Id $m.ProcessId -Force -ErrorAction SilentlyContinue
        }
        Start-Sleep -Milliseconds 1000
    }

    # ── Build the pio argument list ───────────────────────────────────────────
    $pioArgs = if ($Target -eq "run") {
        @("run", "-e", $Environment)
    } else {
        @("run", "-e", $Environment, "-t", $Target)
    }
    if ($UploadPort) { $pioArgs += @("--upload-port", $UploadPort) }

    Write-Host "[build.ps1] env=$Environment target=$Target" -ForegroundColor Cyan
    Write-Host "[build.ps1] $pio $($pioArgs -join ' ')" -ForegroundColor Cyan
    if ($LogFile) {
        Write-Host "[build.ps1] logging output to: $LogFile" -ForegroundColor DarkCyan
    }

    # ── Run pio, optionally teeing stdout+stderr to a log file ────────────────
    # pio writes warnings to stderr; with "Stop" PS 5.1 would turn them into
    # terminating errors, so relax it around the native call.
    $ErrorActionPreference = "Continue"
    if ($LogFile) {
        # Manual tee (not Tee-Object) so we can force UTF-8 — Tee-Object in
        # PowerShell 5.1 has no -Encoding parameter and writes UTF-16, which
        # breaks downstream grep/regex tooling.
        if (Test-Path $LogFile) { Remove-Item -Force $LogFile }
        $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
        $sw = [System.IO.StreamWriter]::new((Resolve-Path -LiteralPath (Split-Path $LogFile -Parent | ForEach-Object { if ($_) { $_ } else { '.' } })).Path + '\' + (Split-Path $LogFile -Leaf), $false, $utf8NoBom)
        try {
            & $pio @pioArgs 2>&1 | ForEach-Object {
                $line = if ($_ -is [System.Management.Automation.ErrorRecord]) { $_.ToString() } else { [string]$_ }
                Write-Host $line
                $sw.WriteLine($line)
            }
        } finally {
            $sw.Flush(); $sw.Dispose()
        }
    } else {
        & $pio @pioArgs
    }
    $exitCode = $LASTEXITCODE

    # ── Summary ───────────────────────────────────────────────────────────────
    if ($exitCode -eq 0) {
        Write-Host "[build.ps1] SUCCESS (exit 0)" -ForegroundColor Green
    } else {
        Write-Host "[build.ps1] FAILED (exit $exitCode)" -ForegroundColor Red
    }

    exit $exitCode
}
finally {
    Pop-Location
}
