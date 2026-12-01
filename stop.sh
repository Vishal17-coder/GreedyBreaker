#!/usr/bin/env bash
# GreedyBreaker: stop the project (Docker).
# Usage: ./stop.sh [--purge] [--yes]
#   --purge  also delete the stored data (database volume)
#   --yes    skip the confirmation question for --purge
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

PURGE=0
ASSUME_YES=0
for arg in "$@"; do
  case "$arg" in
    --purge) PURGE=1 ;;
    --yes)   ASSUME_YES=1 ;;
    -h|--help) sed -n '2,6p' "$0"; exit 0 ;;
    *) echo "Unknown option: $arg (try --help)" >&2; exit 2 ;;
  esac
done

if ! command -v docker >/dev/null 2>&1; then echo "Docker is not installed; nothing to stop."; exit 0; fi
if ! docker info >/dev/null 2>&1; then echo "Docker is not running; nothing to stop."; exit 0; fi

if [ "$PURGE" -eq 1 ]; then
  if [ "$ASSUME_YES" -ne 1 ]; then
    read -r -p "This deletes ALL stored experiments. Type 'yes' to continue: " answer
    [ "$answer" = "yes" ] || { echo "Cancelled."; exit 1; }
  fi
  docker compose down -v --remove-orphans
  echo "GreedyBreaker stopped and data deleted."
else
  docker compose down --remove-orphans
  echo "GreedyBreaker stopped. Your data is kept (use ./stop.sh --purge to delete it)."
fi
