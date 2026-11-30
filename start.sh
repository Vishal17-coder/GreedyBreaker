#!/usr/bin/env bash
# GreedyBreaker: start the whole project (Docker) and wait until it is healthy.
# Usage: ./start.sh [--no-build] [--open]
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

PORT=8080                       # must match the host port in docker-compose.yml
URL="http://localhost:${PORT}"
HEALTH_URL="${URL}/api/v1/health"
WAIT_SECONDS=240

BUILD=1
OPEN=0
for arg in "$@"; do
  case "$arg" in
    --no-build) BUILD=0 ;;
    --open)     OPEN=1 ;;
    -h|--help)
      echo "Usage: ./start.sh [--no-build] [--open]"
      echo "  --no-build  reuse the existing image (faster)"
      echo "  --open      open the app in your browser when ready"
      exit 0 ;;
    *) echo "Unknown option: $arg (try --help)" >&2; exit 2 ;;
  esac
done

if ! command -v docker >/dev/null 2>&1; then
  echo "ERROR: Docker is not installed or not on PATH." >&2
  exit 1
fi
if ! docker info >/dev/null 2>&1; then
  echo "ERROR: Docker is not running. Start Docker Desktop, wait until it says 'running', then retry." >&2
  exit 1
fi
if ! docker compose version >/dev/null 2>&1; then
  echo "ERROR: 'docker compose' (v2) is not available. Update Docker Desktop." >&2
  exit 1
fi

echo "Starting GreedyBreaker..."
if [ "$BUILD" -eq 1 ]; then
  docker compose up -d --build
else
  docker compose up -d
fi

if ! command -v curl >/dev/null 2>&1; then
  echo "curl not found: skipping the health wait. Open ${URL} in your browser in a minute."
  exit 0
fi

echo -n "Waiting for the app to become healthy"
elapsed=0
until curl -fsS --max-time 3 "$HEALTH_URL" >/dev/null 2>&1; do
  if [ "$elapsed" -ge "$WAIT_SECONDS" ]; then
    echo
    echo "ERROR: the app did not become healthy within ${WAIT_SECONDS}s. Last logs:" >&2
    docker compose logs --tail 60 >&2 || true
    exit 1
  fi
  echo -n "."
  sleep 2
  elapsed=$((elapsed + 2))
done
echo
echo "GreedyBreaker is running: ${URL}"
echo "Stop it with: ./stop.sh"

if [ "$OPEN" -eq 1 ]; then
  if command -v xdg-open >/dev/null 2>&1; then xdg-open "$URL" >/dev/null 2>&1 || true
  elif command -v open >/dev/null 2>&1; then open "$URL" || true
  elif command -v explorer.exe >/dev/null 2>&1; then explorer.exe "$URL" || true
  fi
fi
