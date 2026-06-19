#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
INSTALL_PREFIX="${INSTALL_PREFIX:-/opt/autostream/vibra}"
UNIT_SOURCE="$REPO_ROOT/system/systemd/autostream_vibra.service"
UNIT_DEST="${UNIT_DEST:-/etc/systemd/system/autostream_vibra.service}"
ENABLE_SERVICE=0
RESTART_SERVICE=0

usage() {
  cat <<USAGE
Usage: $0 [--enable] [--restart]

Build and install autostream-vibra from this repository.

Options:
  --enable    Enable autostream_vibra.service after installing it.
  --restart   Restart autostream_vibra.service after installing it.
USAGE
}

ensure_autostream_user() {
  if ! getent group autostream >/dev/null; then
    echo "Creating autostream system group"
    groupadd --system autostream
  fi

  if ! getent passwd autostream >/dev/null; then
    echo "Creating autostream system user"
    useradd --system \
      --gid autostream \
      --home-dir /opt/autostream \
      --no-create-home \
      --shell /usr/sbin/nologin \
      autostream
  fi
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --enable)
      ENABLE_SERVICE=1
      ;;
    --restart)
      RESTART_SERVICE=1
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

if [ "$(id -u)" -ne 0 ]; then
  echo "This installer must be run as root." >&2
  exit 1
fi

apt-get update
apt-get install -y build-essential cmake libcurl4-openssl-dev libjson-c-dev
ensure_autostream_user

cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$INSTALL_PREFIX" \
  -DBUILD_TESTING=OFF
cmake --build "$BUILD_DIR" --parallel 2
cmake --install "$BUILD_DIR"

install -d -m 0755 "$(dirname "$UNIT_DEST")"
install -m 0644 "$UNIT_SOURCE" "$UNIT_DEST"

install -d -m 0755 /var/log/autostream
chown autostream:autostream /var/log/autostream

systemctl daemon-reload

if [ "$ENABLE_SERVICE" -eq 1 ]; then
  systemctl enable autostream_vibra.service
fi

if [ "$RESTART_SERVICE" -eq 1 ]; then
  systemctl restart autostream_vibra.service
fi

echo "Installed autostream-vibra to $INSTALL_PREFIX"
