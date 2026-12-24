#!/bin/sh
# ck.sh [regex of interiors] : only the interiors, with their checker -> out_prev/interiors.txt
cd "$(dirname "$0")" || exit 1
ISLA_INT=1 ISLA_CHECK="${1:-1}" timeout ${T:-170} sh b.sh preview 2>&1 | grep -E "error|xception|   at |^interior|^islaneon_.*[0-9]$|^seat|^hang|^hole"
