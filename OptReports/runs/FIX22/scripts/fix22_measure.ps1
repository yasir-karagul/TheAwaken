param(
  [string]$Root = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path,
  [string]$Pass = "run1",
  [int]$Pieces = 2000,
  [int]$Guests = 1,
  [int]$PieceRate = 0
)
# FIX-22 / D11: placed-piece measurement (scene P1) on the co-op harness: PIE listen server + 1 guest in one editor process.
# Same launch line as SimTestReports/runs/COOP/scripts/coop_tests.ps1. Results: <pass>/fix22.log ("FIX22:" lines) and
# <Root>/Saved/FIX22/pieces_<N>.json (copied into <pass>/).
$exe = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dir = Join-Path (Split-Path $PSScriptRoot -Parent) $Pass
New-Item -ItemType Directory -Force $dir | Out-Null
$log = "$dir\fix22.log"
$sw = [Diagnostics.Stopwatch]::StartNew()
$p = Start-Process -FilePath $exe -PassThru -WindowStyle Hidden -ArgumentList @("`"$Root\TheAwaken.uproject`"", "`"-ExecCmds=Automation RunTests Awaken.Coop.Measure.PieceStorage;Quit`"", "`"-TestExit=Automation Test Queue Empty`"", "-Fix22Pieces=$Pieces", "-Fix22Guests=$Guests", "-Fix22PieceRate=$PieceRate", "-unattended", "-nullrhi", "-nosplash", "-NoSound", "-NoPause", "-log", "`"-abslog=$log`"", "`"-ReportExportPath=$dir\report`"")
if (-not $p.WaitForExit(1800000)) { Stop-Process -Id $p.Id -Force; $rc = "TIMEOUT-KILLED" } else { $rc = $p.ExitCode }
$sw.Stop()
"fix22 pieces=$Pieces guests=$Guests rate=$PieceRate rc=$rc seconds=$([int]$sw.Elapsed.TotalSeconds)" | Tee-Object -Append -FilePath "$dir\_result.txt"
Copy-Item "$Root\Saved\FIX22\pieces_${Pieces}_g${Guests}_r${PieceRate}.json" $dir -ErrorAction SilentlyContinue
Select-String -Path $log -Pattern "Test Completed\. Result=|LogAutomationController: Error|Automation Test Queue Empty|FIX22: " | ForEach-Object { $_.Line } | Tee-Object -Append -FilePath "$dir\_result.txt"
