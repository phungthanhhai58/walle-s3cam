$ErrorActionPreference = "Stop"

$Python = Get-Command py -ErrorAction SilentlyContinue
if (-not $Python) {
    throw "Python Launcher (py.exe) was not found. Install Python 3.12 and Git, then reopen PowerShell."
}

$Git = Get-Command git -ErrorAction SilentlyContinue
if (-not $Git) {
    throw "Git was not found. Install Git for Windows, then reopen PowerShell."
}

if (-not $env:MCP_ENDPOINT) {
    $env:MCP_ENDPOINT = Read-Host "Paste the MCP Endpoint for the Wall-E Xiaozhi Agent"
}
if ([string]::IsNullOrWhiteSpace($env:MCP_ENDPOINT) -or -not $env:MCP_ENDPOINT.StartsWith("wss://")) {
    throw "MCP_ENDPOINT must be a complete wss:// URL copied from the target Agent."
}

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Runtime = Join-Path $env:LOCALAPPDATA "WallE\xiaozhi-mcp-bridge"
$ServerScript = Join-Path $PSScriptRoot "safe_calculator.py"
$PinnedCommit = "c537f71d61fd73b47d6c8955b5df6d3721acf4e4"
$Upstream = "https://github.com/78/mcp-calculator.git"

if (-not (Test-Path (Join-Path $Runtime ".git"))) {
    New-Item -ItemType Directory -Force -Path (Split-Path $Runtime) | Out-Null
    git clone --filter=blob:none $Upstream $Runtime
    if ($LASTEXITCODE -ne 0) { throw "Could not clone the official MCP bridge repository." }
}

Push-Location $Runtime
try {
    git fetch --depth 1 origin $PinnedCommit
    if ($LASTEXITCODE -ne 0) { throw "Could not fetch the pinned bridge commit." }
    git checkout --detach $PinnedCommit
    if ($LASTEXITCODE -ne 0) { throw "Could not check out the pinned bridge commit." }

    if (-not (Test-Path ".venv\Scripts\python.exe")) {
        py -3.12 -m venv .venv
        if ($LASTEXITCODE -ne 0) { throw "Python 3.12 was not found. Install Python 3.12." }
    }

    $VenvPython = Join-Path $Runtime ".venv\Scripts\python.exe"
    & $VenvPython -m pip install --upgrade pip
    if ($LASTEXITCODE -ne 0) { throw "pip upgrade failed." }
    & $VenvPython -m pip install -r requirements.txt
    if ($LASTEXITCODE -ne 0) { throw "MCP bridge dependency installation failed." }

    Write-Host ""
    Write-Host "Starting Xiaozhi MCP bridge. Keep this window open."
    Write-Host "Stop with Ctrl+C. The endpoint is not written to disk."
    Write-Host ""

    & $VenvPython mcp_pipe.py $ServerScript
    if ($LASTEXITCODE -ne 0) { throw "MCP bridge exited with an error." }
}
finally {
    Pop-Location
}
