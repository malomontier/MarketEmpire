$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Push-Location $Root
try {
    if (Test-Path .git) { throw 'Git repository already exists; no changes made.' }
    git --version
    if ($LASTEXITCODE -ne 0) { throw 'Git missing.' }
    git lfs version
    if ($LASTEXITCODE -ne 0) { throw 'Git LFS missing.' }
    git var GIT_AUTHOR_IDENT | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Set your Git author identity first.' }
    git init -b main
    if ($LASTEXITCODE -ne 0) { throw 'git init failed.' }
    git lfs install --local
    if ($LASTEXITCODE -ne 0) { throw 'git lfs install failed.' }
    git add .
    if ($LASTEXITCODE -ne 0) { throw 'git add failed.' }
    git commit -m 'chore: initialize Unreal Engine supermarket prototype'
    if ($LASTEXITCODE -ne 0) { throw 'git commit failed.' }
} finally { Pop-Location }
