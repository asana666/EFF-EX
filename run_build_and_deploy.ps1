$ErrorActionPreference = 'Stop'
$repo = 'C:\Users\asus\Desktop\EFF-EX\repo'
$srcDll = Join-Path $repo 'bin\resource-directory-entry-format3\eff.dll'
$dstDll = 'D:\GRYPHLINK\games\EndField Game\plugin\eff.dll'
$doneFile = Join-Path $repo 'build_diag_v2.done'
$logFile = Join-Path $repo 'deploy_auto.log'

Set-Location $repo
if (Test-Path $doneFile) { Remove-Item $doneFile -Force }
"STARTED $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" | Set-Content $logFile -Encoding UTF8

& cmd.exe /c "run_build_diag_v2.bat"
$doneText = if (Test-Path $doneFile) { (Get-Content $doneFile -Raw).Trim() } else { "NO_DONE_FILE" }
"BUILD_RESULT $doneText $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" | Add-Content $logFile -Encoding UTF8

if ($doneText -notmatch 'EXIT=0') {
    "ABORTED_BUILD_FAILED" | Add-Content $logFile -Encoding UTF8
    exit 1
}

$waited = 0
while ($true) {
    $busy = [bool](Get-Process -Name "Endfield","PlatformProcess" -ErrorAction SilentlyContinue)
    if (-not $busy) {
        try {
            Copy-Item -Path $srcDll -Destination $dstDll -Force
            break
        } catch {
            if ($waited -eq 0) {
                "WAITING_FILE_UNLOCK $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" | Add-Content $logFile -Encoding UTF8
            }
        }
    } else {
        if ($waited -eq 0) {
            "WAITING_FOR_GAME_OR_LAUNCHER_EXIT $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" | Add-Content $logFile -Encoding UTF8
        }
    }
    if ($waited -ge 600) {
        "TIMEOUT_LOCKED" | Add-Content $logFile -Encoding UTF8
        exit 2
    }
    Start-Sleep -Seconds 5
    $waited += 5
}

$h1 = (Get-FileHash $srcDll -Algorithm SHA256).Hash
$h2 = (Get-FileHash $dstDll -Algorithm SHA256).Hash
if ($h1 -eq $h2) {
    "DEPLOYED_OK SHA256=$h2 $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')" | Add-Content $logFile -Encoding UTF8
} else {
    "DEPLOY_HASH_MISMATCH SRC=$h1 DST=$h2" | Add-Content $logFile -Encoding UTF8
    exit 3
}
