#!/usr/bin/env bash
# RC guardrail: fail if the obs-outputs plugin would silently lose MP4/MOV.
#
# Root cause this guards against: obs-outputs.so imports obs_parse_hevc_packet
# (HEVC) from libobs. Building with ENABLE_HEVC=OFF leaves that symbol missing,
# the plugin fails to load at runtime, and MP4/MOV recording silently
# disappears. This test makes that regression fail at test time instead of in
# the field.
#
# How it works (no display required):
#   1. Locate obs-outputs.so and libobs.so under the runtime directory.
#   2. Prove the HEVC contract: every obs_parse_hevc* symbol the plugin
#      imports is defined by libobs (nm-based, no loading needed).
#   3. Prove the plugin is dlopen-able with all dependencies resolved.
#   4. Prove the MP4/MOV output id strings ("mp4_output" / "mov_output") and
#      their HEVC codec capability ("hevc") are present in the plugin binary.
#
# We intentionally do NOT drive obs_module_load() here: it requires libobs to
# be initialized with obs_startup() first, which is not safe to do from a raw
# headless process. The four checks above together are the load-time contract
# OBS's own module loader depends on.

set -u

die() {
    echo "FAIL: $*" >&2
    exit 1
}

RUNTIME_DIR="${OBS_PRO_RUNTIME_DIR:-$1}"
[[ -n "${RUNTIME_DIR}" ]] || die "runtime directory missing (set OBS_PRO_RUNTIME_DIR or pass as $1)"
[[ -d "${RUNTIME_DIR}" ]] || die "runtime directory not found: ${RUNTIME_DIR}"

find_runtime_file() {
    local pattern="$1" dir hit
    for dir in "${RUNTIME_DIR}" "${RUNTIME_DIR}/lib" "${RUNTIME_DIR}/lib/obs-plugins" "${RUNTIME_DIR}/plugins" "${RUNTIME_DIR}/bin"; do
        hit="$(ls -1 "${dir}"/${pattern} 2>/dev/null | head -n1 || true)"
        if [[ -n "${hit}" ]]; then
            echo "${hit}"
            return
        fi
    done
    return 1
}

so_file="$(find_runtime_file 'obs-outputs.so*')" || die "obs-outputs.so not found under ${RUNTIME_DIR}"
libobs="$(find_runtime_file 'libobs.so*')" || die "libobs.so not found under ${RUNTIME_DIR}"
echo "obs-outputs.so: ${so_file}"
echo "libobs:         ${libobs}"

# 2) HEVC symbol contract (nm-based; no dlopen needed).
if command -v nm >/dev/null 2>&1; then
    required="$(nm -D --undefined-only "${so_file}" 2>/dev/null | awk '{print $NF}' | grep '^obs_parse_hevc' | sort -u)"
    for sym in ${required}; do
        nm -D --defined-only "${libobs}" 2>/dev/null | grep -q " T ${sym}$" ||
            die "libobs is missing required symbol: ${sym}"
        echo "symbol ok: ${sym}"
    done
fi

# 3) Plugin is dlopen-able with all dependencies resolved (RTLD_NOW forces
#    full symbol resolution — the exact failure mode of the silent MP4 bug).
command -v python3 >/dev/null 2>&1 || die "python3 not available"
python3 - "${so_file}" <<'PY' || die "obs-outputs.so failed to dlopen with RTLD_NOW"
import ctypes, sys
try:
    ctypes.CDLL(sys.argv[1])
except OSError as exc:
    sys.stderr.write("dlopen failed: %s\n" % exc)
    sys.exit(1)
print("dlopen ok (RTLD_NOW, all deps resolved)")
PY

# 4) MP4/MOV output ids and HEVC codec capability are present in the binary.
for needle in "mp4_output" "mov_output" "hevc"; do
    if grep -aq "$needle" "${so_file}"; then
        echo "binary contains: ${needle}"
    else
        die "obs-outputs.so does not contain expected string: ${needle}"
    fi
done

echo "PASS: obs-outputs HEVC contract + MP4/MOV registration guardrails hold"
