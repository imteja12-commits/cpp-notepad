#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TP_DIR="${ROOT_DIR}/third_party"
mkdir -p "${TP_DIR}"

SDL2_VER="2.32.10"
SDL2_TTF_VER="2.24.0"

if [[ ! -d "${TP_DIR}/SDL2-${SDL2_VER}" ]]; then
  echo "Downloading SDL2-${SDL2_VER}..."
  curl -fsSL -o "${TP_DIR}/SDL2-${SDL2_VER}.tar.gz" \
    "https://github.com/libsdl-org/SDL/releases/download/release-${SDL2_VER}/SDL2-${SDL2_VER}.tar.gz"
  tar -xzf "${TP_DIR}/SDL2-${SDL2_VER}.tar.gz" -C "${TP_DIR}"
  rm -f "${TP_DIR}/SDL2-${SDL2_VER}.tar.gz"
else
  echo "SDL2-${SDL2_VER} already present."
fi

if [[ ! -d "${TP_DIR}/SDL2_ttf-${SDL2_TTF_VER}" ]]; then
  echo "Downloading SDL2_ttf-${SDL2_TTF_VER}..."
  curl -fsSL -o "${TP_DIR}/SDL2_ttf-${SDL2_TTF_VER}.tar.gz" \
    "https://github.com/libsdl-org/SDL_ttf/releases/download/release-${SDL2_TTF_VER}/SDL2_ttf-${SDL2_TTF_VER}.tar.gz"
  tar -xzf "${TP_DIR}/SDL2_ttf-${SDL2_TTF_VER}.tar.gz" -C "${TP_DIR}"
  rm -f "${TP_DIR}/SDL2_ttf-${SDL2_TTF_VER}.tar.gz"
else
  echo "SDL2_ttf-${SDL2_TTF_VER} already present."
fi

echo "Done. Vendored dependencies ready in ${TP_DIR}"
