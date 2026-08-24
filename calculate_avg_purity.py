import re

def calculate_averages(summary_file):
    with open(summary_file, 'r') as f:
        lines = f.readlines()
    
    # Skip header and separator
    data_lines = [line for line in lines if '|' in line and 'Trace File' not in line and ':---' not in line]
    
    counts = [0] * 8  # 8, 16, 32, 64, 128, 256, 512, 1024
    sums = [0.0] * 8
    
    for line in data_lines:
        # Extract values between |
        parts = [p.strip() for p in line.split('|')][2:-1] # Skip tracer name and first empty
        for i, val in enumerate(parts):
            if '%' in val:
                num = float(val.replace('%', ''))
                sums[i] += num
                counts[i] += 1
                
    averages = [s / c if c > 0 else 0 for s, c in zip(sums, counts)]
    sizes = [8, 16, 32, 64, 128, 256, 512, 1024]
    
    print("AVERAGE PURITY (Across 21 Traces):")
    print("-" * 35)
    for s, a in zip(sizes, averages):
        if s <= 128:
            print(f"Region Size {s:>4} LPNs: {a:6.2f}%")

if __name__ == "__main__":
    calculate_averages("region_size_sweep_summary.md")
