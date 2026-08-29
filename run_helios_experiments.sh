#!/bin/bash
# =============================================================================
# HELIOS experiment orchestrator
# -----------------------------------------------------------------------------
# Runs the full configuration matrix (baseline / RADP / HELIOS + ablations)
# SERIALLY over every trace in traces_smaller/, and collects results into a
# per-config / per-trace directory tree.
#
# The mode/ablation knobs are COMPILE-TIME globals in
# simplessd/icl/global_point.cc, so each configuration is applied by editing
# that file and rebuilding. Only global_point.cc recompiles between configs, so
# the incremental `make` is quick.
#
# Modeled on run_all.sh, but serial (no tmux) and multi-config.
#
# Usage:
#   ./run_helios_experiments.sh
#
# Optional environment overrides:
#   BUILD_DIR   build directory              (default: build_helios)
#   TRACE_DIR   directory of trace files     (default: traces_smaller)
#   RESULT_DIR  output root                  (default: helios_results/<ts>)
#   JOBS        parallel build jobs          (default: 8)
#   CONFIGS_SEL space-separated config names to run (default: all)
# =============================================================================

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$REPO_ROOT" || exit 1

BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build_helios}"
TRACE_DIR="${TRACE_DIR:-$REPO_ROOT/traces_smaller}"
RESULT_DIR="${RESULT_DIR:-$REPO_ROOT/helios_results/$(date +%Y%m%d_%H%M%S)}"
JOBS="${JOBS:-8}"

SIM_CFG="$REPO_ROOT/config/sample.cfg"
SSD_CFG="$REPO_ROOT/simplessd/config/sample.cfg"
GP="$REPO_ROOT/simplessd/icl/global_point.cc"
SIM_BIN="$BUILD_DIR/simplessd-standalone"

# -----------------------------------------------------------------------------
# Knob helpers (pattern-based sed; preserves trailing comments)
# -----------------------------------------------------------------------------
set_bool() {  # set_bool NAME true|false
  sed -i -E "s/^(bool $1[[:space:]]*=[[:space:]]*)(true|false)(;.*)$/\1$2\3/" "$GP"
}
set_int() {   # set_int NAME VALUE   (uint32_t / int knobs)
  sed -i -E "s/^((uint32_t|int) $1[[:space:]]*=[[:space:]]*)[0-9]+(;.*)$/\1$3\3/" "$GP"
}

reset_knobs() {
  # All mutually-exclusive mode knobs OFF.
  for k in oracleRun useHistoryBasedPrediction enablePHFTL enableRegionML \
           enableMiDAS enableLogOracle enableRADP enableHELIOS; do
    set_bool "$k" false
  done
  # HELIOS sub-features default ON (only take effect when enableHELIOS=true).
  set_bool enableHeliosDeathTime true
  set_bool enableHeliosSegAwareGC true
  set_bool enableHeliosGCLearn true
}

# -----------------------------------------------------------------------------
# Configuration matrix:  "name|knob=val,knob=val,..."
# (empty knob list = baseline greedy FTL)
# -----------------------------------------------------------------------------
CONFIGS=(
  "baseline|"
  "radp|enableRADP=true"
  "helios_full|enableHELIOS=true"
  "helios_no_deathtime|enableHELIOS=true,enableHeliosDeathTime=false"
  "helios_no_segawaregc|enableHELIOS=true,enableHeliosSegAwareGC=false"
  "helios_no_gclearn|enableHELIOS=true,enableHeliosGCLearn=false"
)

# ---- Optional sweeps (uncomment to enable; each adds a rebuild+run per trace) --
# Region-size sensitivity (R = 1<<regionShiftBit -> 64/128/256/512):
#   "helios_R64|enableHELIOS=true,#regionShiftBit=6"
#   "helios_R256|enableHELIOS=true,#regionShiftBit=8"
#   "helios_R512|enableHELIOS=true,#regionShiftBit=9"
# Segment-count sensitivity:
#   "helios_K4|enableHELIOS=true,#numLogSegments=4"
#   "helios_K8|enableHELIOS=true,#numLogSegments=8"
# (A '#' prefix on a knob marks it as an INTEGER knob, handled below.)

# -----------------------------------------------------------------------------
mkdir -p "$RESULT_DIR"
echo "[orch] repo    = $REPO_ROOT"
echo "[orch] build   = $BUILD_DIR"
echo "[orch] traces  = $TRACE_DIR"
echo "[orch] results = $RESULT_DIR"
echo "[orch] jobs    = $JOBS"

if [ ! -d "$TRACE_DIR" ] || [ -z "$(ls -A "$TRACE_DIR" 2>/dev/null)" ]; then
  echo "[orch] ERROR: no traces found in $TRACE_DIR"; exit 1
fi

# Configure the build once.
if [ ! -f "$BUILD_DIR/CMakeCache.txt" ]; then
  echo "[orch] configuring cmake (-DDEBUG_BUILD=off) ..."
  mkdir -p "$BUILD_DIR"
  ( cd "$BUILD_DIR" && cmake -DDEBUG_BUILD=off .. ) || { echo "[orch] cmake FAILED"; exit 1; }
fi

# Backup global_point.cc and restore it on exit (keep the repo default clean).
cp "$GP" "$GP.orchbak"
restore_gp() { [ -f "$GP.orchbak" ] && cp "$GP.orchbak" "$GP" && rm -f "$GP.orchbak"; }
trap restore_gp EXIT

SUMMARY="$RESULT_DIR/summary.txt"
: > "$SUMMARY"
echo "config,trace,exit_code,run_log" > "$RESULT_DIR/index.csv"

for entry in "${CONFIGS[@]}"; do
  cfg_name="${entry%%|*}"
  cfg_knobs="${entry#*|}"

  # Optional config selection filter.
  if [ -n "${CONFIGS_SEL:-}" ] && [[ " $CONFIGS_SEL " != *" $cfg_name "* ]]; then
    continue
  fi

  echo ""
  echo "=================================================================="
  echo "[orch] CONFIG: $cfg_name   knobs: ${cfg_knobs:-<baseline>}"
  echo "=================================================================="

  reset_knobs
  if [ -n "$cfg_knobs" ]; then
    IFS=',' read -ra pairs <<< "$cfg_knobs"
    for p in "${pairs[@]}"; do
      key="${p%%=*}"; val="${p#*=}"
      if [[ "$key" == \#* ]]; then
        set_int "${key#\#}" "$val"      # integer knob (e.g. #numLogSegments=8)
      else
        set_bool "$key" "$val"          # boolean knob
      fi
    done
  fi

  echo "[orch] building (make -j$JOBS) ..."
  if ! make -C "$BUILD_DIR" -j"$JOBS" > "$RESULT_DIR/build_${cfg_name}.log" 2>&1; then
    echo "[orch] BUILD FAILED for $cfg_name (see build_${cfg_name}.log) -- skipping"
    continue
  fi

  for TRACE in "$TRACE_DIR"/*; do
    [ -f "$TRACE" ] || continue
    tname="$(basename "$TRACE")"
    out="$RESULT_DIR/$cfg_name/$tname"
    mkdir -p "$out"

    temp_cfg="$out/temp.cfg"
    sed -e "s|TRACE_FILE_PATH|$TRACE|g" \
        -e "s|LOG_FILE_PATH|$out/stats.log|g" \
        "$SIM_CFG" > "$temp_cfg"

    echo "[orch] RUN $cfg_name / $tname ..."
    start=$(date +%s)
    "$SIM_BIN" "$temp_cfg" "$SSD_CFG" "$out" > "$out/run.log" 2>&1
    rc=$?
    dur=$(( $(date +%s) - start ))
    echo "$cfg_name,$tname,$rc,$out/run.log" >> "$RESULT_DIR/index.csv"

    # Curate the key metrics into a single summary file.
    {
      echo "===== $cfg_name / $tname  (exit=$rc, ${dur}s) ====="
      grep -E "TotalFtlWriteRequests|gcWritesPages|gcErasePages|BlockToBlockMovement|totalValidPageMovement|\[HELIOS|\[RADP_SUMMARY" \
           "$out/run.log" 2>/dev/null
      echo ""
    } >> "$SUMMARY"

    echo "[orch]   done exit=$rc in ${dur}s -> $out/run.log"
  done
done

echo ""
echo "[orch] ALL DONE."
echo "[orch] Summary : $SUMMARY"
echo "[orch] Index   : $RESULT_DIR/index.csv"
