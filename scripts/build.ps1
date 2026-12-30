# Adapted from ThyHolyJebus77's ThirdAge-Recomp PR #2.
# See BUILD.md. One gameplay build owns the staged runtime and generated sources.
param(
    [switch]$SkipAnalysis,
    [switch]$CombatCandidate,
    [ValidateSet('Combined')]
    [string]$Collector = 'Combined',
    [switch]$Debug,
    [switch]$DryRun,
    [string]$Generator,
    [ValidateRange(1, 32)][int]$Jobs = 2
)
$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent $PSScriptRoot
$Vendor = Join-Path $RepoRoot 'vendor\xboxrecomp'
$Patch = Join-Path $RepoRoot 'scripts\xboxrecomp-flag-joins.patch'
$SteeringPatch = Join-Path $RepoRoot 'scripts\xboxrecomp-rsqrtps.patch'
# -CombatCandidate and -Collector Combined remain aliases for old invocations.
$Work = Join-Path $RepoRoot 'build\gameplay'
$ProfileArgs = @('--gameplay')
$ToolsDir = Join-Path $Work 'xbox'
$BuildDir = Join-Path $Work 'cmake'
$Recomp = Join-Path $Work 'recomp'
$GenDir = Join-Path $Recomp 'gen'
$SeedFunctions = Join-Path $RepoRoot 'config\seed_functions.json'
$ManualC = Join-Path $RepoRoot 'src\recomp_manual.c'
$Python = Join-Path $RepoRoot '.venv\Scripts\python.exe'
$XbePath = Join-Path $RepoRoot 'dump\game_files\default.xbe'
$AnalysisJson = Join-Path $Work 'default_analysis.json'
$Configuration = if ($Debug) { 'Debug' } else { 'Release' }
$CmakeExe = (Get-Command cmake.exe -CommandType Application | Select-Object -First 1).Source
$Git = (Get-Command git.exe -CommandType Application | Select-Object -First 1).Source
$Pin = 'd6c032e16a0f247ff19e1171ed959229370400f5'
$Stamp = Join-Path $Work 'generated.sha256'
$ExePath = Join-Path $BuildDir "$Configuration\third_age_recomp.exe"

function Invoke-Step {
    param(
        [Parameter(Mandatory = $true)][string]$Label,
        [Parameter(Mandatory = $true)][string]$Executable,
        [Parameter(Mandatory = $false)][string[]]$Arguments = @(),
        [Parameter(Mandatory = $false)][string]$WorkingDirectory = $RepoRoot
    )

    Write-Host ''
    Write-Host "=== $Label ===" -ForegroundColor Cyan

    $parts = @()
    $exeDisplay = $Executable
    if ($exeDisplay -match '\s') { $exeDisplay = '"' + $exeDisplay + '"' }
    $parts += $exeDisplay
    foreach ($arg in $Arguments) {
        if ($arg -match '\s') {
            $parts += '"' + $arg + '"'
        } else {
            $parts += $arg
        }
    }
    $line = $parts -join ' '

    if ($DryRun) {
        Write-Host "[dry-run] would run: $line  (cwd: $WorkingDirectory)"
        return
    }

    Write-Host "> $line"

    Push-Location $WorkingDirectory
    try {
        & $Executable @Arguments
        $code = $LASTEXITCODE
    } finally {
        Pop-Location
    }

    if ($code -ne 0) {
        Write-Host ''
        Write-Host "ERROR: '$Label' failed with exit code $code." -ForegroundColor Red
        exit $code
    }
}


if (!(Test-Path -LiteralPath "$Vendor\.git")) { throw 'Run git submodule update --init --recursive first.' }
$head = & $Git -C $Vendor rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $head -ne $Pin) { throw "Expected XboxRecomp $Pin. Use a clean checkout with its pinned submodule." }
foreach ($file in @($Patch, $SteeringPatch, $SeedFunctions, $ManualC, $XbePath)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing input: $file" }
}
if ((Get-FileHash -LiteralPath $XbePath).Hash -ne 'a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d') {
    throw 'Unsupported default.xbe. Check the North American version 8 identity in README.md.'
}
$identity = @($Pin, (Get-FileHash $Patch).Hash, (Get-FileHash $SteeringPatch).Hash, (Get-FileHash $SeedFunctions).Hash, (Get-FileHash $ManualC).Hash) -join ':'
if (!(Test-Path -LiteralPath $Python -PathType Leaf)) { throw 'Create the local .venv and install Capstone (BUILD.md).' }
if ($SkipAnalysis) {
    if (!(Test-Path $Stamp) -or (Get-Content $Stamp -Raw).Trim() -ne $identity -or
        !(Test-Path "$GenDir\recomp_dispatch.c") -or !(Test-Path "$GenDir\recomp_types.h")) {
        throw 'Missing or stale generated sources. See BUILD.md for a clean rebuild.'
    }
} else {
    if (Test-Path $Work) { throw "$Work already exists. Use -SkipAnalysis or move that directory aside first." }
    Invoke-Step 'Check Capstone' $Python @('-B', '-c', 'import capstone')
    # Clone only committed tools. Applying the patch never dirties the submodule.
    Invoke-Step 'Copy pinned tools' $Git @('clone','--no-hardlinks','--no-checkout','--quiet',$Vendor,$ToolsDir)
    Invoke-Step 'Select pin' $Git @('checkout','--quiet','--detach',$Pin) $ToolsDir
    Invoke-Step 'Apply compiler fixes' $Git @('apply','--check',$Patch) $ToolsDir
    Invoke-Step 'Patch isolated tools' $Git @('apply',$Patch) $ToolsDir
    Invoke-Step 'Check steering patch' $Git @('apply','--check',$SteeringPatch) $ToolsDir
    Invoke-Step 'Patch packed steering' $Git @('apply',$SteeringPatch) $ToolsDir
    Invoke-Step 'Parse XBE' $Python @('-m','tools.xbe_parser',$XbePath,'--json',$AnalysisJson) $ToolsDir
    Invoke-Step 'Disassemble' $Python @('-m','tools.disasm',$XbePath,'--analysis-json',$AnalysisJson,'--text-only','--seed-functions',$SeedFunctions,'--extra-sections','D3D,XPP,XGRPH,D3DX,DSOUND,DOLBY') $ToolsDir
    Invoke-Step 'Identify functions' $Python @('-m','tools.func_id',$XbePath,'-v') $ToolsDir
    Invoke-Step 'Analyze ABI' $Python @('-m','tools.abi_analysis',$XbePath,'-v') $ToolsDir
    Invoke-Step 'Generate code' $Python @('-m','tools.recomp',$XbePath,'--all','--split','1000','--exclude-manual',$ManualC,'--gen-dir',$GenDir) $ToolsDir
    if (!$DryRun) {
        if (!(Test-Path "$GenDir\recomp_dispatch.c") -or !(Test-Path "$GenDir\recomp_types.h")) { throw 'Generation incomplete.' }
        Set-Content -LiteralPath $Stamp -Value $identity -Encoding ASCII
    }
}
Invoke-Step 'Verify packed steering' $Python @('-B', "$RepoRoot\scripts\verify_steering.py", $GenDir)
Invoke-Step 'Prepare guarded GP service' $Python (@('-B', "$RepoRoot\scripts\prepare_clean_audio.py") + $ProfileArgs)
Invoke-Step 'Prepare D3D12 gameplay renderer' $Python (@('-B', "$RepoRoot\scripts\prepare_renderer.py") + $ProfileArgs)
Invoke-Step 'Stage gameplay runtime' $Python @('-B', "$RepoRoot\scripts\prepare_gameplay.py")
$configure = @("-DPython3_EXECUTABLE:FILEPATH=$Python","-DTHIRDAGE_GAMEPLAY_DIR:PATH=$Work","-DTHIRDAGE_GP_CHUNK:FILEPATH=$Work\gp\recomp_0013.c",
               "-DTHIRDAGE_APU_RESEARCH_SOURCE:FILEPATH=$ToolsDir\src\apu\thirdage_gp_service.c",'-S',$RepoRoot,'-B',$BuildDir,'-A','x64',"-DXBOXRECOMP_DIR:PATH=$ToolsDir","-DTHIRDAGE_RECOMP_DIR:PATH=$Recomp")
# Retire the old independent combat cache switches on incremental builds.
$profileName = 'Combined'
$configure += @('-UTHIRDAGE_COMBAT_*', '-UTHIRDAGE_DRAW_VERTEX_CACHE',
                '-UTHIRDAGE_GPU_P8', '-UTHIRDAGE_GPU_EFFECTS',
                "-DTHIRDAGE_RENDER_PROFILE:STRING=$profileName")
if ($Generator) { $configure += @('-G',$Generator) }
Invoke-Step 'Configure' $CmakeExe $configure
Invoke-Step "Build $Configuration" $CmakeExe @('--build',$BuildDir,'--config',$Configuration,'--target','third_age_recomp','--parallel',"$Jobs")
if (!$DryRun -and !(Test-Path $ExePath)) { throw "Missing output: $ExePath" }
Write-Host "Executable: $ExePath"
