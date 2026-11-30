#!/usr/bin/env bash

set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
installed_binary="${project_dir}/install/bin/ogro"
build_binary="${project_dir}/build/ogro"

if [[ -x "${installed_binary}" ]]; then
    ogro_binary="${installed_binary}"
elif [[ -x "${build_binary}" ]]; then
    ogro_binary="${build_binary}"
else
    printf '%s\n' "OGRO todavía no está compilado." >&2
    printf '%s\n' "Ejecuta: cmake -S \"${project_dir}\" -B \"${project_dir}/build\" -DCMAKE_BUILD_TYPE=Release" >&2
    printf '%s\n' "         cmake --build \"${project_dir}/build\" --parallel 2" >&2
    exit 1
fi

if ! command -v pw-jack >/dev/null 2>&1; then
    printf '%s\n' "No se encontró pw-jack; instala o habilita pipewire-jack." >&2
    exit 1
fi

if [[ $# -eq 0 ]]; then
    set -- --gui
fi

exec pw-jack "${ogro_binary}" "$@"
