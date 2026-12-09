#!/bin/sh
# Ask for the MQTT broker address and login and store them in the kiosk's
# environment file. The password is typed at a hidden prompt, so it never
# appears on a command line, in shell history or in this repository.
#
#   sudo scripts/set-mqtt-login.sh
set -eu

ENV_FILE="${KIOSK_ENV_FILE:-/etc/kiosk/kiosk.env}"

if [ ! -f "$ENV_FILE" ]; then
    echo "$ENV_FILE not found - run scripts/install.sh first." >&2
    exit 1
fi

current() {
    sed -n "s/^$1=//p" "$ENV_FILE" | tail -n 1
}

# Replace KEY=... in place (or append it), keeping comments and order.
set_var() {
    tmp="$(mktemp "${ENV_FILE}.XXXXXX")"
    KEY="$1" VALUE="$2" awk '
        index($0, ENVIRON["KEY"] "=") == 1 { print ENVIRON["KEY"] "=" ENVIRON["VALUE"]; done = 1; next }
        { print }
        END { if (!done) print ENVIRON["KEY"] "=" ENVIRON["VALUE"] }
    ' "$ENV_FILE" > "$tmp"
    chmod 600 "$tmp"
    mv "$tmp" "$ENV_FILE"
}

# systemd reads the file literally, but quotes and backslashes have a meaning there.
check_plain() {
    case "$2" in
        *\"* | *\'* | *\\*)
            echo "$1 must not contain quotes or backslashes." >&2
            exit 1
            ;;
    esac
}

# Prompt with the current value as the default; the answer lands in $answer.
ask() {
    default="$(current "$1")"
    printf '%s [%s]: ' "$2" "$default"
    read -r answer
    [ -n "$answer" ] || answer="$default"
    check_plain "$2" "$answer"
}

# Collect everything first so a rejected answer leaves the file untouched.
# The broker is usually another machine (the one running Mosquitto or Home
# Assistant), so "localhost" is only right if it runs on this very device.
ask KIOSK_MQTT_HOST "Address of the machine running the MQTT broker"
host="$answer"
if [ -z "$host" ]; then
    echo "The broker address is required." >&2
    exit 1
fi
ask KIOSK_MQTT_PORT "Broker port"
port="$answer"
ask KIOSK_MQTT_USER "MQTT user"
user="$answer"

printf 'MQTT password (hidden, empty keeps the current one): '
trap 'stty echo 2>/dev/null || true' EXIT INT TERM
stty -echo 2>/dev/null || true
read -r password
stty echo 2>/dev/null || true
printf '\n'
[ -z "$password" ] || check_plain "The password" "$password"

set_var KIOSK_MQTT_HOST "$host"
set_var KIOSK_MQTT_PORT "$port"
set_var KIOSK_MQTT_USER "$user"
[ -z "$password" ] || set_var KIOSK_MQTT_PASSWORD "$password"
set_var KIOSK_DEMO 0
chmod 600 "$ENV_FILE"
echo "Saved to $ENV_FILE (demo mode switched off)."

if command -v systemctl >/dev/null 2>&1 && systemctl cat kiosk.service >/dev/null 2>&1; then
    systemctl restart kiosk.service
    echo "kiosk.service restarted. Check it with: journalctl -u kiosk -n 20"
fi
