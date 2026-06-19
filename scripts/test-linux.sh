#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build-wsl}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"
RUN_SERVICE_VERIFY=1
RUN_DAEMON_SMOKE=1

usage() {
  cat <<USAGE
Usage: $0 [--build-dir PATH] [--skip-service-verify] [--skip-daemon-smoke]

Run the Linux/WSL verification suite without installing the daemon.

Options:
  --build-dir PATH        CMake build directory. Defaults to ./build-wsl.
  --skip-service-verify   Skip systemd-analyze verification.
  --skip-daemon-smoke     Skip the Unix socket ping smoke test.
USAGE
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --build-dir)
      if [ "$#" -lt 2 ]; then
        echo "--build-dir requires a path" >&2
        exit 2
      fi
      BUILD_DIR="$2"
      shift
      ;;
    --skip-service-verify)
      RUN_SERVICE_VERIFY=0
      ;;
    --skip-daemon-smoke)
      RUN_DAEMON_SMOKE=0
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
  shift
done

require_command() {
  if ! command -v "$1" >/dev/null 2>&1; then
    echo "Missing required command: $1" >&2
    return 1
  fi
}

missing=0
for command_name in cmake ctest c++ bash pkg-config python3; do
  if ! require_command "$command_name"; then
    missing=1
  fi
done

if ! pkg-config --exists libcurl 2>/dev/null; then
  echo "Missing libcurl development package; install libcurl4-openssl-dev." >&2
  missing=1
fi

if ! pkg-config --exists json-c 2>/dev/null; then
  echo "Missing json-c development package; install libjson-c-dev." >&2
  missing=1
fi

if [ "$missing" -ne 0 ]; then
  echo "Install dependencies with:" >&2
  echo "  sudo apt-get update" >&2
  echo "  sudo apt-get install -y build-essential cmake libcurl4-openssl-dev libjson-c-dev pkg-config python3" >&2
  exit 1
fi

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DBUILD_TESTING=ON
cmake --build "$BUILD_DIR" --parallel 2
ctest --test-dir "$BUILD_DIR" --output-on-failure

bash -n "$REPO_ROOT/scripts/install-vibra-mini.sh"
bash -n "$REPO_ROOT/scripts/test-linux.sh"

if grep -R -E \
  'autostream[_-]vibra' \
  "$REPO_ROOT/README.md" \
  "$REPO_ROOT/CMakeLists.txt" \
  "$REPO_ROOT/daemon" \
  "$REPO_ROOT/docs" \
  "$REPO_ROOT/lib" \
  "$REPO_ROOT/scripts" \
  "$REPO_ROOT/system" \
  "$REPO_ROOT/tests"; then
  echo "Legacy daemon name found." >&2
  exit 1
fi

if [ "$RUN_SERVICE_VERIFY" -eq 1 ]; then
  if command -v systemd-analyze >/dev/null 2>&1; then
    systemd-analyze verify "$REPO_ROOT/system/systemd/vibra-mini.service"
  else
    echo "Skipping systemd unit verification: systemd-analyze not found."
  fi
fi

if [ "$RUN_DAEMON_SMOKE" -eq 1 ]; then
  DAEMON="$BUILD_DIR/vibra-mini"
  SOCKET_PATH="$(mktemp -u /tmp/vibra-mini-test.XXXXXX.sock)"
  LOG_PATH="$(mktemp /tmp/vibra-mini-test.XXXXXX.log)"
  DAEMON_PID=""

  cleanup() {
    if [ -n "$DAEMON_PID" ] && kill -0 "$DAEMON_PID" >/dev/null 2>&1; then
      kill "$DAEMON_PID" >/dev/null 2>&1 || true
      wait "$DAEMON_PID" >/dev/null 2>&1 || true
    fi
    rm -f "$SOCKET_PATH" "$LOG_PATH"
  }
  trap cleanup EXIT

  "$DAEMON" --socket "$SOCKET_PATH" --log-level debug >"$LOG_PATH" 2>&1 &
  DAEMON_PID=$!

  python3 - "$SOCKET_PATH" <<'PY'
import socket
import sys
import time

path = sys.argv[1]
deadline = time.time() + 5.0
while time.time() < deadline:
    try:
        client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        client.connect(path)
        break
    except OSError:
        time.sleep(0.05)
else:
    raise SystemExit("daemon socket was not created")

with client:
    client.sendall(b'{"type":"ping"}\n')
    response = client.recv(4096)

if not response.startswith(b'{"ok":true,"type":"pong"'):
    raise SystemExit("unexpected ping response: %r" % (response,))
PY
fi

echo "Linux/WSL verification passed."
