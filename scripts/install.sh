#!/bin/sh
# Build the kiosk and install it as a systemd service.
# Run on the Raspberry Pi, as root, from anywhere inside the repository:
#   sudo scripts/install.sh            install build tools, build, install
#   sudo scripts/install.sh --no-apt   skip the apt step
set -eu

cd "$(dirname "$0")/.."

if [ "$(id -u)" -ne 0 ]; then
    echo "Run as root: sudo scripts/install.sh" >&2
    exit 1
fi

if [ "${1:-}" != "--no-apt" ]; then
    apt-get update
    apt-get install -y --no-install-recommends \
        build-essential cmake git pkg-config libdrm-dev libmosquitto-dev
fi

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"

install -m 0755 build/kiosk /usr/local/bin/kiosk
install -d -m 0755 /etc/kiosk
if [ ! -f /etc/kiosk/kiosk.env ]; then
    install -m 0600 config/kiosk.example.env /etc/kiosk/kiosk.env
    echo "Created /etc/kiosk/kiosk.env - edit it before starting the service."
fi
install -m 0644 systemd/kiosk.service /etc/systemd/system/kiosk.service
systemctl daemon-reload
systemctl enable kiosk.service

echo
echo "Installed. Next:"
echo "  1. edit /etc/kiosk/kiosk.env (broker address and credentials)"
echo "  2. systemctl restart kiosk"
echo "  3. journalctl -u kiosk -f"
