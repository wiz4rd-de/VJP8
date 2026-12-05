#!/usr/bin/env bash
# Ubuntu 24.04 packages for the JUCE build (webkit2gtk-4.1) and the headless runs.
set -euo pipefail
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  build-essential cmake ninja-build pkg-config xvfb zip unzip \
  libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev libfreetype-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev \
  libgtk-3-dev libwebkit2gtk-4.1-dev ladspa-sdk
