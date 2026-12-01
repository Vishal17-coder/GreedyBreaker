#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODE="${1:-all}"

run_engine() {
  echo "=== [Linux Engine] Configuring & Building into engine/build-linux ==="
  cmake -G Ninja -S "$ROOT_DIR/engine" -B "$ROOT_DIR/engine/build-linux" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$ROOT_DIR/engine/build-linux"
  echo "=== [Linux Engine] Running CTest ==="
  ctest --test-dir "$ROOT_DIR/engine/build-linux" --output-on-failure
}

run_backend() {
  echo "=== [Linux Backend] Running Maven tests against Linux engine binary ==="
  export GREEDYBREAKER_ENGINE_PATH="$ROOT_DIR/engine/build-linux/bin/greedybreaker_cli"
  cd "$ROOT_DIR/backend"
  chmod +x ./mvnw
  ./mvnw -B test
}

run_frontend() {
  echo "=== [Linux Frontend] Running npm ci, typecheck, lint, test, build ==="
  cd "$ROOT_DIR/frontend"
  if [ ! -d node_modules ] || [ ! -f node_modules/.package-lock.json ] || ! cmp -s package-lock.json node_modules/.package-lock.json; then
    npm ci
    cp package-lock.json node_modules/.package-lock.json
  fi
  npx tsc -b --noEmit
  npm run lint
  if node -e "const p=require('./package.json'); process.exit(p.scripts && p.scripts.test ? 0 : 1)"; then
    npm test -- --run
  else
    echo "NOTE: frontend test script not yet configured."
  fi
  npm run build
}

case "$MODE" in
  engine) run_engine ;;
  backend) run_backend ;;
  frontend) run_frontend ;;
  all)
    run_engine
    run_backend
    run_frontend
    ;;
  *)
    echo "Usage: $0 [all|engine|backend|frontend]" >&2
    exit 1
    ;;
esac
