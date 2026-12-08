#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

if ! pkg-config --exists gtk+-3.0 alsa; then
    echo "Missing build headers. On Debian/Ubuntu install standard system packages:"
    echo "  sudo apt update && sudo apt install -y build-essential pkg-config libgtk-3-dev libasound2-dev"
    exit 1
fi

echo "=== Building otp_rtty_keytracker_linux (Debian/Ubuntu GTK3 + ALSA) ==="
gcc -O2 -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L \
    main_gtk.c audio_alsa.c \
    ../../core/keybook.c ../../core/otp_core.c ../../core/rtty_dsp.c ../../core/wav_io.c \
    -o ../../otp_rtty_keytracker_linux \
    $(pkg-config --cflags --libs gtk+-3.0 alsa) -lpthread -lm

echo "Build succeeded: ../../otp_rtty_keytracker_linux"
