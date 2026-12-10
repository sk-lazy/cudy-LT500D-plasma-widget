#!/bin/sh
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
command -v kpackagetool6 >/dev/null 2>&1 || {
    echo "kpackagetool6 is not installed." >&2
    exit 1
}

kpackagetool6 --type Plasma/Applet --upgrade "$project_dir/cudy-router-widget"
exec "$project_dir/preview.sh" "$@"
