#!/bin/bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PYTHON_OUT_DIR="${SCRIPT_DIR}/../python/mbus/idl"
VENV_BIN_DIR="${SCRIPT_DIR}/../../../workenv/bin"

if [ -d "${VENV_BIN_DIR}" ]; then
	export PATH="${VENV_BIN_DIR}:${PATH}"
fi

cd "${SCRIPT_DIR}"

# Topic / QoS-profile registry -> C/C++/Python constants.
# Validates every QoS name against config/mbus_qos.xml; fails on mismatch.
python3 "${SCRIPT_DIR}/gen_topics.py"

# python
mkdir -p "${PYTHON_OUT_DIR}"
find "${PYTHON_OUT_DIR}" -mindepth 1 -maxdepth 1 -type d -exec rm -rf {} +
find "${SCRIPT_DIR}" -mindepth 1 -maxdepth 1 -type d -exec rm -rf {} +

for idl_file in idl_*.idl; do
	idlc -l py "${idl_file}"
done

for generated_dir in "${SCRIPT_DIR}"/*; do
	if [ -d "${generated_dir}" ] && [ -f "${generated_dir}/__init__.py" ]; then
		mv "${generated_dir}" "${PYTHON_OUT_DIR}/"
	fi
done

# C
# idlc -l c common.idl
# idlc -l c control.idl
# idlc -l c WebRtc_Signaling.idl
# C++
# idlc -l cxx common.idl
# idlc -l cxx control.idl
