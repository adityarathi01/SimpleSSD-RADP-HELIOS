#!/bin/bash

# Script to run ML accuracy analysis for all workloads in a results directory
# and consolidate the output into a single summary file.

if [ "$#" -lt 1 ]; then
    echo "Usage: $0 <results_directory> [num_segments]"
    echo "Example: $0 8march_ML12_6_20M 12"
    exit 1
fi

RESULTS_DIR=$1
NUM_SEGMENTS=${2:-12}
OUTPUT_FILE="${RESULTS_DIR}/accuracy_summary.txt"
ORACLE_DIR="/home/aditya/WaqarsCopy/lpn_reqid_traces"
CALCULATOR="/home/aditya/WaqarsCopy/ml_accuracy_calculator.py"

# Absolute path for results directory
ABS_RESULTS_DIR=$(realpath "${RESULTS_DIR}")

echo "Accuracy Summary for Simulation: ${RESULTS_DIR}" > "${OUTPUT_FILE}"
echo "Date: $(date)" >> "${OUTPUT_FILE}"
echo "Segments: ${NUM_SEGMENTS}" >> "${OUTPUT_FILE}"
echo "========================================" >> "${OUTPUT_FILE}"

echo "Starting batch accuracy analysis for ${ABS_RESULTS_DIR}..."

# Find all subdirectories that contain a run.log file
# We sort them to process in a consistent order
SCANNED_COUNT=0
PROCESSED_COUNT=0

find "${ABS_RESULTS_DIR}" -name "run.log" | sort | while read -r log_path; do
    ((SCANNED_COUNT++))
    workload_dir=$(dirname "${log_path}")
    workload_name=$(basename "${workload_dir}")
    
    # Logic to find the corresponding oracle file in lpn_reqid_traces
    # We try different matching patterns
    oracle_file=""
    
    # 1. Exact match (e.g., web_0.txt_reqids.txt)
    if [ -f "${ORACLE_DIR}/${workload_name}_reqids.txt" ]; then
        oracle_file="${ORACLE_DIR}/${workload_name}_reqids.txt"
    # 2. Stripped extension match (e.g., web_0.txt -> web_0_reqids.txt)
    else
        stripped_name="${workload_name%.*}"
        if [ -f "${ORACLE_DIR}/${stripped_name}_reqids.txt" ]; then
            oracle_file="${ORACLE_DIR}/${stripped_name}_reqids.txt"
        fi
    fi
    
    if [ -n "${oracle_file}" ]; then
        echo "[+] Processing ${workload_name}..."
        echo -e "\n========================================" >> "${OUTPUT_FILE}"
        echo "WORKLOAD: ${workload_name}" >> "${OUTPUT_FILE}"
        echo "LOG FILE: ${log_path}" >> "${OUTPUT_FILE}"
        echo "ORACLE:   ${oracle_file}" >> "${OUTPUT_FILE}"
        echo "----------------------------------------" >> "${OUTPUT_FILE}"
        
        # Run the calculator and append its output to the summary file
        python3 "${CALCULATOR}" "${log_path}" "${oracle_file}" "${NUM_SEGMENTS}" >> "${OUTPUT_FILE}"
        ((PROCESSED_COUNT++))
    else
        echo "[!] Warning: No oracle file found for ${workload_name} (Checked ${ORACLE_DIR})"
        echo -e "\n========================================" >> "${OUTPUT_FILE}"
        echo "WORKLOAD: ${workload_name} - MISSING ORACLE" >> "${OUTPUT_FILE}" >> "${OUTPUT_FILE}"
    fi
done

echo -e "\nBatch analysis complete."
echo "Results consolidated in: ${OUTPUT_FILE}"
