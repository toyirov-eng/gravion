#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${HOME}/.local/bin"
VSCODE_EXT_DIR="${HOME}/.vscode/extensions/toyirov.gravion-lang-1.1.0"
CURSOR_EXT_DIR="${HOME}/.cursor/extensions/toyirov.gravion-lang-1.1.0"

HEADLESS_ONLY=0
for arg in "$@"; do
  if [ "$arg" = "--headless" ]; then
    HEADLESS_ONLY=1
  fi
done

echo "==> Installing Gravion (.grv) CLI and VS Code extension..."

mkdir -p "${BIN_DIR}"

has_linux_gui_deps() {
  if [ "$(uname -s)" != "Linux" ]; then
    return 0
  fi
  if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists raylib 2>/dev/null; then
    return 0
  fi
  printf '#include <X11/Xlib.h>\n#include <GL/gl.h>\n' | "${CXX:-g++}" -E - >/dev/null 2>&1
}

if [ "${HEADLESS_ONLY}" -eq 1 ]; then
  echo "==> Building Gravion headless CLI (--headless)..."
  make -C "${ROOT_DIR}" headless
  cp "${ROOT_DIR}/build/gravion" "${BIN_DIR}/gravion"
  chmod +x "${BIN_DIR}/gravion"
  echo "==> Installed headless CLI binary: ${BIN_DIR}/gravion"
elif command -v cmake >/dev/null 2>&1 && has_linux_gui_deps; then
  echo "==> Building Gravion with CMake + raylib (downloads raylib 5.5 on first build; pass --headless to skip GUI)..."
  if cmake -S "${ROOT_DIR}" -B "${ROOT_DIR}/build" -DCMAKE_BUILD_TYPE=Release && \
     cmake --build "${ROOT_DIR}/build" -j; then
    cp "${ROOT_DIR}/build/gravion" "${BIN_DIR}/gravion"
    chmod +x "${BIN_DIR}/gravion"
    echo "==> Installed GUI binary: ${BIN_DIR}/gravion"
  else
    echo "==> Raylib/CMake build unavailable; falling back to headless CLI build..."
    make -C "${ROOT_DIR}" headless
    cp "${ROOT_DIR}/build/gravion" "${BIN_DIR}/gravion"
    chmod +x "${BIN_DIR}/gravion"
  fi
else
  if command -v cmake >/dev/null 2>&1 && [ "$(uname -s)" = "Linux" ]; then
    echo "==> X11/OpenGL dev headers not found (install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev for GUI window)."
    echo "==> Building headless CLI instead..."
  else
    echo "==> CMake not found; building headless CLI with Make..."
  fi
  make -C "${ROOT_DIR}" headless
  cp "${ROOT_DIR}/build/gravion" "${BIN_DIR}/gravion"
  chmod +x "${BIN_DIR}/gravion"
fi

if [ -d "${HOME}/.vscode" ]; then
  rm -rf "${VSCODE_EXT_DIR}"
  mkdir -p "${VSCODE_EXT_DIR}"
  cp -R "${ROOT_DIR}/vscode-gravion/." "${VSCODE_EXT_DIR}/"
  echo "==> Installed VS Code extension to ${VSCODE_EXT_DIR}"
fi

if [ -d "${HOME}/.cursor" ]; then
  rm -rf "${CURSOR_EXT_DIR}"
  mkdir -p "${CURSOR_EXT_DIR}"
  cp -R "${ROOT_DIR}/vscode-gravion/." "${CURSOR_EXT_DIR}/"
  echo "==> Installed Cursor extension to ${CURSOR_EXT_DIR}"
fi

case ":${PATH}:" in
  *":${BIN_DIR}:"*) ;;
  *)
    for rc in "${HOME}/.bashrc" "${HOME}/.zshrc"; do
      if [ -f "${rc}" ] && ! grep -q "${BIN_DIR}" "${rc}"; then
        printf '\nexport PATH="%s:$PATH"\n' "${BIN_DIR}" >> "${rc}"
      fi
    done
    echo "==> Added ${BIN_DIR} to shell PATH (restart terminal or run: export PATH=\"${BIN_DIR}:\$PATH\")"
    ;;
esac

echo ""
echo "Done! Now you can run any simulation from anywhere:"
echo "  gravion examples/newtons_cradle.grv"
echo "Or open any .grv file in VS Code and click the Play button!"
