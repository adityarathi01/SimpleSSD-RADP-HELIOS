import sys
import os
import bisect
import csv

def load_oracle_ground_truth(oracle_file):
    """Load LPN -> [seq1, seq2, ...] from the oracle _reqids.txt file."""
    print(f"Loading oracle ground truth from {oracle_file}...")
    ground_truth = {}
    if not os.path.exists(oracle_file):
        print(f"Error: Oracle file {oracle_file} not found.")
        return None
    
    with open(oracle_file, 'r') as f:
        for line in f:
            parts = line.split()
            if not parts: continue
            lpn = int(parts[0])
            # These are sequence numbers/timestamps from the trace
            ticks = [int(x) for x in parts[1:]]
            ground_truth[lpn] = ticks
    return ground_truth

def get_oracle_segment(lpn, current_index, ground_truth, num_segments):
    """Replicate classifyForLogOracle logic from C++ using index-based lookup."""
    if lpn not in ground_truth:
        return 0 # Unknown
    
    ticks = ground_truth[lpn]
    
    # 1. Check if dead/infinite (last access or beyond)
    if current_index + 1 >= len(ticks):
        return num_segments - 1 # Dead segment
    
    current_req = ticks[current_index]
    next_req = ticks[current_index + 1]
    invalidation_time = next_req - current_req if next_req > current_req else 0

    # 2. Special case for 2 segments
    if num_segments <= 2:
        return 0
    
    # 3. Dynamic Exponential Mapping (Base-4)
    segment_number = 0
    threshold = 4
    
    while segment_number < num_segments - 2 and invalidation_time > threshold:
        threshold *= 4
        segment_number += 1
        
    return segment_number

def main():
    if len(sys.argv) < 3:
        print("Usage: python3 ml_accuracy_calculator.py <run_log> <oracle_reqids_file> [num_segments]")
        sys.exit(1)
    
    run_log = sys.argv[1]
    oracle_file = sys.argv[2]
    num_segments = int(sys.argv[3]) if len(sys.argv) > 3 else 12

    ground_truth = load_oracle_ground_truth(oracle_file)
    if ground_truth is None: return

    print(f"Analyzing predictions from {run_log}...")
    total_correct = 0
    total_samples = 0
    
    # Track how many times each LPN has appeared to sync with simulator's observedWriteCount
    lpn_observed_counts = {}
    
    per_segment_correct = [0] * num_segments
    per_segment_total = [0] * num_segments

    with open(run_log, 'r') as f:
        for line in f:
            if "[RADP_PREDICT]" not in line:
                continue
            
            try:
                # Extract the CSV part after the tag
                data_part = line.split("[RADP_PREDICT]")[1].strip()
                row = data_part.split(",")
                
                lpn = int(row[0])
                # Note: row[1] is the simulation tick, which we now ignore in favor of index-based matching
                ml_segment = int(row[2])
                
                # Get the current occurrence index for this LPN
                current_index = lpn_observed_counts.get(lpn, 0)
                
                oracle_segment = get_oracle_segment(lpn, current_index, ground_truth, num_segments)
                
                # Update counts for next occurrence
                lpn_observed_counts[lpn] = current_index + 1
                
                total_samples += 1
                if ml_segment == oracle_segment:
                    total_correct += 1
                    per_segment_correct[oracle_segment] += 1
                
                per_segment_total[oracle_segment] += 1

                if total_samples % 500000 == 0:
                    print(f"Processed {total_samples} predictions...")
            except Exception as e:
                # Skip malformed lines
                continue

    if total_samples == 0:
        print("No samples found.")
        return

    print("\n" + "="*50)
    print(f"ACCURACY SUMMARY (Index-Based Matching)")
    print("-" * 50)
    print(f"Total Samples:    {total_samples}")
    print(f"Correct:          {total_correct}")
    print(f"Overall Accuracy: {(total_correct / total_samples) * 100:.2f}%")
    print("="*50)

    print("\nPer-Segment Accuracy Analysis (vs Ground Truth):")
    print(f"{'Segment':<10} {'Accuracy':<12} {'Count':<10}")
    print("-" * 35)
    for i in range(num_segments):
        if per_segment_total[i] > 0:
            acc = (per_segment_correct[i] / per_segment_total[i]) * 100
            print(f"{i:<10} {acc:10.2f}% {per_segment_total[i]:<10}")
        else:
            print(f"{i:<10} {'N/A':<12} 0")
    print("-" * 35)

if __name__ == "__main__":
    main()
