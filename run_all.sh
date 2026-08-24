#!/bin/bash

# Paths
SIM_BIN="/home/aditya/WaqarsCopy/simplessd-standalone"
SIM_CFG="/home/aditya/WaqarsCopy/config/sample.cfg"
SSD_CFG="/home/aditya/WaqarsCopy/simplessd/config/sample.cfg"
TRACE_DIR="/home/aditya/simulator/traces"
OUT_BASE="/home/aditya/WaqarsCopy/10june_RADP_gcefficiencytracker"

# Ensure output base exists
mkdir -p "$OUT_BASE"

# Start tmux session
SESSION="simplessd_batch"
tmux new-session -d -s "$SESSION" -n "dummy" "echo 'Batch session started...' && bash"

CPU=0
for TRACE in "$TRACE_DIR"/*; do
    TRACE_NAME=$(basename "$TRACE")
    OUT_DIR="$OUT_BASE/$TRACE_NAME"
    mkdir -p "$OUT_DIR"

    # Create temp config with correct trace path and unique log file
    TEMP_CFG="$OUT_DIR/temp.cfg"
    sed -e "s|TRACE_FILE_PATH|$TRACE|g" \
        -e "s|LOG_FILE_PATH|$OUT_DIR/stats.log|g" \
        "$SIM_CFG" > "$TEMP_CFG"

    echo ">>> Scheduling $TRACE_NAME on CPU core $CPU ..."

    # Launch simulation in tmux window with dedicated CPU core
    tmux new-window -t "$SESSION" -n "$TRACE_NAME" \
        "taskset -c $CPU $SIM_BIN \"$TEMP_CFG\" \"$SSD_CFG\" \"$OUT_DIR\" > \"$OUT_DIR/run.log\" 2>&1; \
         echo '>>> Finished $TRACE_NAME on CPU $CPU'; bash"

    # Round-robin CPU assignment
    CPU=$(( (CPU + 1) % $(nproc) ))
done

# Remove dummy window
tmux kill-window -t "$SESSION:0"

echo "All simulations launched in tmux session: $SESSION"
echo "Attach with: tmux attach -t $SESSION"
