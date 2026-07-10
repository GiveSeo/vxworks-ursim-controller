#!/usr/bin/env bash
# Starts URSim in the background via docker compose.
# See docs/SETUP_UBUNTU.md.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

docker compose up -d

echo "URSim starting. noVNC: http://localhost:6080/vnc.html"
echo "Dashboard Server: localhost:29999  Secondary: localhost:30002  RTDE: localhost:30004"
