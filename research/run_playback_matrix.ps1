param([ValidateSet('normal','telemetry')][string]$Phase='normal')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$saveRoot = Join-Path $env:LOCALAPPDATA "xboxrecomp"
$originalBackup = Join-Path $env:LOCALAPPDATA "xboxrecomp-playback-original-20261012"
$python = Join-Path $env:USERPROFILE ".cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
$cases = @(
    @{ Name='matched-old-off-b'; Build='old'; Usb=$false },
    @{ Name='matched-new-off-b'; Build='new'; Usb=$false },
    @{ Name='matched-old-on-b'; Build='old'; Usb=$true },
    @{ Name='matched-new-on-b'; Build='new'; Usb=$true }
)
if ($Phase -eq 'telemetry') {
    $cases = @(
        @{ Name='trace-old-off-a'; Build='old'; Usb=$false; Trace=$true },
        @{ Name='trace-new-off-a'; Build='new'; Usb=$false; Trace=$true },
        @{ Name='trace-managed-new-off-a'; Build='new'; Usb=$false; Trace=$true; Managed=$true },
        @{ Name='trace-native-new-off-b'; Build='new'; Usb=$false; Trace=$true },
        @{ Name='trace-managed-new-off-b'; Build='new'; Usb=$false; Trace=$true; Managed=$true }
    )
}
# Explicit targets, no recursive deletion, no replacement of an existing backup.
if ((Resolve-Path -LiteralPath $saveRoot).Path -ne $saveRoot) { throw 'Unexpected save root' }
if (Test-Path -LiteralPath $originalBackup) { throw 'Original backup already exists' }
if (Get-Process third_age_recomp -ErrorAction SilentlyContinue) { throw 'Game process exists' }
foreach ($case in $cases) {
    $archive = "$env:LOCALAPPDATA\xboxrecomp-playback-$($case.Name)"
    if (Test-Path -LiteralPath $archive) { throw "Test archive already exists: $archive" }
    if (Test-Path -LiteralPath "$projectRoot\dump\analysis\matched-playback\$($case.Name).json") { throw 'Run already exists' }
}
$movedOriginal = $false
$activeCase = 'incomplete'
try {
    Rename-Item -LiteralPath $saveRoot -NewName (Split-Path $originalBackup -Leaf)
    $movedOriginal = $true
    if (Test-Path -LiteralPath $saveRoot) { throw 'Save root still exists; isolation failed' }
    Write-Output "Original storage preserved at $originalBackup"
    foreach ($case in $cases) {
        $activeCase = $case.Name
        New-Item -ItemType Directory -Path $saveRoot | Out-Null
        @{ disposable=$true; initial_state='empty'; case=$case.Name; original_backup=$originalBackup } |
            ConvertTo-Json | Set-Content -LiteralPath "$saveRoot\matched-playback-test.json" -Encoding utf8
        $arguments = @('-B', "$projectRoot\research\playback_compare.py", '--build', $case.Build,
                       '--name', $case.Name, '--seconds', '90')
        if ($case.Usb) { $arguments += '--usb' }
        if ($case.Trace) { $arguments += '--audio-trace' }
        if ($case.Managed) { $arguments += '--managed-redirection' }
        & $python @arguments
        if ($LASTEXITCODE -ne 0) { throw "Harness failed: $($case.Name)" }
        if (Get-Process third_age_recomp -ErrorAction SilentlyContinue) { throw 'Test process remains' }
        $archive = "$env:LOCALAPPDATA\xboxrecomp-playback-$($case.Name)"
        Rename-Item -LiteralPath $saveRoot -NewName (Split-Path $archive -Leaf)
        if (Test-Path -LiteralPath $saveRoot) { throw 'Disposable save root still exists' }
        Write-Output "Disposable state retained at $archive"
    }
} finally {
    if ($movedOriginal) {
        # Do not restore shared storage while an owned test could still use it.
        if (Get-Process third_age_recomp -ErrorAction SilentlyContinue) {
            throw "A test process remains. Original storage is safe at $originalBackup; restoration deferred."
        }
        if (Test-Path -LiteralPath $saveRoot) {
            $archive = "$env:LOCALAPPDATA\xboxrecomp-playback-$activeCase"
            if (Test-Path -LiteralPath $archive) { throw 'Archive collision; original backup preserved' }
            Rename-Item -LiteralPath $saveRoot -NewName (Split-Path $archive -Leaf)
        }
        Rename-Item -LiteralPath $originalBackup -NewName 'xboxrecomp'
        Write-Output 'Original shared storage restored intact.'
    }
}
