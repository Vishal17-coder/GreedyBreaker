param(
    [ValidateSet("all", "engine", "backend", "frontend")]
    [string]$Target = "all"
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

function Invoke-Checked {
    param([scriptblock]$Cmd)
    & $Cmd
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code $LASTEXITCODE"
    }
}

if ($Target -eq "all" -or $Target -eq "engine") {
    Write-Host ">>> Building Docker engine-dev image (gcc:14 + cmake + ninja)..."
    Invoke-Checked { docker build -q -t greedybreaker/engine-dev:local -f (Join-Path $RepoRoot "scripts\Dockerfile.engine-dev") (Join-Path $RepoRoot "scripts") | Out-Null }
    Write-Host ">>> Running Engine build & ctest in Docker..."
    Invoke-Checked {
        docker run --rm `
            -v "${RepoRoot}:/workspace" `
            -w /workspace `
            greedybreaker/engine-dev:local `
            bash /workspace/scripts/test-linux.sh engine
    }
}

if ($Target -eq "all" -or $Target -eq "backend") {
    Write-Host ">>> Running Spring Boot backend tests in maven:3.9-eclipse-temurin-21..."
    Invoke-Checked {
        docker run --rm `
            -v "${RepoRoot}:/workspace" `
            -v "gb_m2_cache:/root/.m2" `
            -v "gb_backend_target:/workspace/backend/target" `
            -w /workspace `
            maven:3.9-eclipse-temurin-21 `
            bash /workspace/scripts/test-linux.sh backend
    }
}

if ($Target -eq "all" -or $Target -eq "frontend") {
    Write-Host ">>> Running Frontend checks in node:22-bookworm-slim..."
    Invoke-Checked {
        docker run --rm `
            -v "${RepoRoot}:/workspace" `
            -v "gb_frontend_node_modules:/workspace/frontend/node_modules" `
            -v "gb_frontend_dist:/workspace/frontend/dist" `
            -w /workspace `
            node:22-bookworm-slim `
            bash /workspace/scripts/test-linux.sh frontend
    }
}
