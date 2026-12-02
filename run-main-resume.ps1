# Auto-resume: finish the missing main-stage configs for dangnhh_win_docker,
# then commit + push. Safe to re-run: experiment.py skips `done` configs.
# Started detached — no waiting. Progress: see results/run-main-resume.log
$ErrorActionPreference = 'Continue'
Set-Location $PSScriptRoot
$log = Join-Path $PSScriptRoot 'results\run-main-resume.log'
"[{0}] RESUME START — dangnhh_win_docker --stages main --threads 1,2,4,8" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') | Out-File $log -Append
docker compose run --rm exp python3 tools/experiment.py --platform dangnhh_win_docker --stages main --threads 1,2,4,8 2>&1 | Tee-Object -FilePath $log -Append
$code = $LASTEXITCODE
"[{0}] MAIN EXIT CODE {1}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), $code | Out-File $log -Append
if ($code -ne 0) { "FAILED — re-run this script to resume (done configs are skipped)." | Out-File $log -Append; exit $code }
git add results/platform_dangnhh_win_docker.json results/dangnhh_win_docker
git commit -m "results: complete dangnhh_win_docker main stage (threads 1,2,4,8, reps 10)" 2>&1 | Out-File $log -Append
git push origin main 2>&1 | Out-File $log -Append
"[{0}] PUSH DONE" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') | Out-File $log -Append
