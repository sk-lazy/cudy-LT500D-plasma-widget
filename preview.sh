#!/bin/sh
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
command -v plasmoidviewer >/dev/null 2>&1 || {
    echo "plasmoidviewer is not installed. Install the KDE Plasma development tools package." >&2
    exit 1
}

exec plasmoidviewer --applet "$project_dir/cudy-router-widget" "$@"
