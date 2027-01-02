#!/usr/bin/env bash
set -euo pipefail

# Launches the system Blender with existing ROCm/HIP runtime and hipcc from
# ~/.unsloth when present, plus a versioned libamdhip64.so.5 compatibility shim
# for Ubuntu's Blender 4.0.2 loader. Falls back cleanly to standard blender if absent.

HIP_LIB_DIR="${HOME}/.unsloth/llama.cpp/build/bin"
HIPCC_DIR="${HOME}/.unsloth/studio/unsloth_studio/bin"
SHIM_DIR="${XDG_CACHE_HOME:-${HOME}/.cache}/ophd_hipshim"

EXTRA_LD=""
if [[ -d "${HIP_LIB_DIR}" ]] && { [[ -e "${HIP_LIB_DIR}/libamdhip64.so.7" ]] || [[ -e "${HIP_LIB_DIR}/libamdhip64.so" ]]; }; then
    if [[ ! -e "${HIP_LIB_DIR}/libamdhip64.so.5" ]] && [[ -e "${HIP_LIB_DIR}/libamdhip64.so.7" ]]; then
        mkdir -p "${SHIM_DIR}"
        ln -sf "${HIP_LIB_DIR}/libamdhip64.so.7" "${SHIM_DIR}/libamdhip64.so.5"
        EXTRA_LD="${SHIM_DIR}:${HIP_LIB_DIR}"
    else
        EXTRA_LD="${HIP_LIB_DIR}"
    fi
fi

if [[ -n "${EXTRA_LD}" ]]; then
    export LD_LIBRARY_PATH="${EXTRA_LD}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
fi

if [[ -x "${HIPCC_DIR}/hipcc" ]]; then
    export PATH="${HIPCC_DIR}:${PATH}"
fi

exec blender "$@"
