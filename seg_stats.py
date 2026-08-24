import os
import re

root_dir = "/home/aditya/WaqarsCopy/15nov_logbasedOracle_exp4.16weighted3.5_20M"   # change this to your parent directory containing trace folders


output = ["Trace,Total,Seg0,Seg1,Seg2,Seg3,Seg4,Seg5,Seg6,Seg7,Seg8,Seg9"]

for folder in sorted(os.listdir(root_dir)):
    runlog = os.path.join(root_dir, folder, "run.log")
    if not os.path.isfile(runlog):
        continue

    with open(runlog, "r") as f:
        lines = f.readlines()

    # Find LAST "[Log Oracle Stats]"
    start = None
    for i, line in enumerate(lines):
        if "[Log Oracle Stats]" in line:
            start = i

    if start is None:
        continue

    block = lines[start:start+20]

    # Extract total writes
    m = re.search(r"Total=(\d+)", block[0])
    total = m.group(1) if m else "0"

    segvals = ["0"] * 10

    for line in block:
        m = re.search(r"^\s*Segment\s+([0-9]+):\s+([0-9]+)", line)
        if m:
            seg_index = int(m.group(1))
            seg_count = m.group(2)
            if 0 <= seg_index <= 9:
                segvals[seg_index] = seg_count

    row = ",".join([folder, total] + segvals)
    output.append(row)

with open("log_oracle_stats.csv", "w") as f:
    f.write("\n".join(output))