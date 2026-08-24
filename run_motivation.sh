#!/bin/bash

# =================================================================
# Motivation 1: GC-Aware Lifetime Tracker
# =================================================================

# 1. Compile the simulator (already done if 'make' passes)
echo "Building..."
make -j$(nproc)

if [ $? -ne 0 ]; then
    echo "Build failed!"
    exit 1
fi

# 2. Pick a trace to run (Update with your own trace path)
TRACE_PATH="/home/aditya/simulator/traces/prn_0.txt"
if [ ! -f "$TRACE_PATH" ]; then
    echo "Warning: Trace $TRACE_PATH not found, update the script."
fi

# 3. Create a temporary output dir
OUT_DIR="./motivation_results"
mkdir -p $OUT_DIR

# 4. Generate a temporary config pointing to the trace
echo "Generating temp.cfg..."
cat simplessd/config/sample.cfg > $OUT_DIR/temp.cfg
# (assuming you replace TRACE_FILE_PATH here like in sweep_radp.py)
sed -i "s|TRACE_FILE_PATH|${TRACE_PATH}|g" $OUT_DIR/temp.cfg
sed -i "s|LOG_FILE_PATH|${OUT_DIR}/stats.log|g" $OUT_DIR/temp.cfg

echo "Running Baseline Simulation with Motivation Tracker turned ON..."
# Run baseline
./simplessd-standalone $OUT_DIR/temp.cfg simplessd/config/sample.cfg $OUT_DIR > $OUT_DIR/run.log 2>&1

echo "Done! Check $OUT_DIR/run.log for the motivation table at the end."
cat $OUT_DIR/run.log | grep -A 20 "GC-Aware Motivation Tracker Stats"
