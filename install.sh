#!/bin/sh
# One-command install: put the calculator in rescue mode (hold 6, press RESET, release 6), then run ./install.sh
set -e
cd "$(dirname "$0")"
command -v node >/dev/null || { echo "Node.js 18+ is needed: https://nodejs.org"; exit 1; }
[ -d node_modules/usb ] || npm install --silent
node tools/install.mjs "$@"
