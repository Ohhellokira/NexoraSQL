#!/bin/sh
set -e

REPO="Ohhellokira/NexoraSQL"
BIN_NAME="nexorasql"
INSTALL_DIR="$HOME/.local/bin"

if [ "$(uname -s)" != "Linux" ]; then
    echo "This installer is for Linux. On Windows, grab nexorasql-windows-x64.exe from:"
    echo "  https://github.com/$REPO/releases/latest"
    exit 1
fi

if [ "$(uname -m)" != "x86_64" ]; then
    echo "Only x86_64 builds are published right now (found $(uname -m))."
    exit 1
fi

ICON_DIR="$HOME/.local/share/icons"
DESKTOP_DIR="$HOME/.local/share/applications"

mkdir -p "$INSTALL_DIR" "$ICON_DIR" "$DESKTOP_DIR"

URL="https://github.com/$REPO/releases/latest/download/nexorasql-linux-x64"
echo "Downloading NexoraSQL..."
curl -fsSL "$URL" -o "$INSTALL_DIR/$BIN_NAME"
chmod +x "$INSTALL_DIR/$BIN_NAME"

curl -fsSL "https://raw.githubusercontent.com/$REPO/main/res/nexorasql.png" -o "$ICON_DIR/nexorasql.png"

cat > "$DESKTOP_DIR/nexorasql.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=NexoraSQL
Comment=SQLite database editor
Exec=$INSTALL_DIR/$BIN_NAME
Icon=$ICON_DIR/nexorasql.png
Categories=Development;Database;
Terminal=false
EOF

command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache "$ICON_DIR" >/dev/null 2>&1 || true

echo "Installed to $INSTALL_DIR/$BIN_NAME"
echo "Added to your app launcher/search as NexoraSQL."

case ":$PATH:" in
    *":$INSTALL_DIR:"*) ;;
    *)
        echo ""
        echo "$INSTALL_DIR isn't on your PATH. Add this to your shell profile:"
        echo "  export PATH=\"\$HOME/.local/bin:\$PATH\""
        ;;
esac

echo "Run it with: $BIN_NAME (or find NexoraSQL in your app launcher)"
