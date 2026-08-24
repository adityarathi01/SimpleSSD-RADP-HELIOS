import numpy as np
import matplotlib.pyplot as plt

# Workload names
workloads = [
    "LUN_1", "LUN_2", "LUN_3", "LUN_4", "LUN_5", "LUN_6", "LUN_7",
    "hm_0", "prn_0", "prn_1", "proj_0", "proj_1", "proj_2",
    "prxy_0", "prxy_1", "src1_0", "src1_2", "src2_1",
    "stg_0", "ts_0", "usr_0", "usr_1", "usr_2", "web_0", "AVG"
]

# Data format: (ReadDead%, ReadAsso%, WriteDead%, WriteAsso%)
data = [
    (96.28, 3.72, 97.94, 2.06),
    (81.78, 18.22, 89.33, 10.67),
    (85.33, 14.67, 90.36, 9.64),
    (83.87, 16.13, 87.73, 12.27),
    (90.93, 9.07, 88.67, 11.33),
    (88.94, 11.06, 89.93, 10.07),
    (94.50, 5.50, 96.19, 3.81),
    (25.58, 74.42, 31.58, 68.42),
    (53.77, 46.23, 64.10, 35.90),
    (67.43, 32.57, 80.18, 19.82),
    (48.98, 51.02, 20.65, 79.35),
    (93.47, 6.53, 96.53, 3.47),
    (96.61, 3.39, 99.01, 0.99),
    (29.75, 70.25, 24.94, 75.06),
    (1.96, 98.04, 71.95, 28.05),
    (99.94, 0.06, 76.18, 23.82),
    (78.81, 21.19, 8.59, 91.41),
    (87.67, 12.33, 99.35, 0.65),
    (94.58, 5.42, 21.98, 78.02),
    (44.15, 55.85, 46.84, 53.16),
    (44.29, 55.71, 34.19, 65.81),
    (92.52, 7.48, 95.55, 4.45),
    (86.07, 13.93, 67.03, 32.97),
    (57.12, 42.88, 25.42, 74.58),
    (71.85, 28.15, 66.84, 33.16)
]

read_dead = [x[0] for x in data]
read_asso = [x[1] for x in data]
write_dead = [x[2] for x in data]
write_asso = [x[3] for x in data]

# Plot configuration
num_workloads = len(workloads)
gap = 0.7  # Space between workload groups
x_positions = np.linspace(0, num_workloads * (1 + gap), num_workloads)
width = 0.6
newwidth = 1.5

fig, ax = plt.subplots(figsize=(16, 4))

# Stacked bars for Reads
ax.bar(x_positions - 0.25, read_dead, width, label='Read Dead', color='#729FCF', edgecolor='black', linewidth=newwidth)
ax.bar(x_positions - 0.25, read_asso, width, bottom=read_dead, label='Read long reuse ', color='#9A66C6', edgecolor='black', linewidth=newwidth)

# Stacked bars for Writes
ax.bar(x_positions + 0.35, write_dead, width, label='Write Dead', color='#E8A87C', edgecolor='black', linewidth=newwidth)
ax.bar(x_positions + 0.35, write_asso, width, bottom=write_dead, label='Write long reuse ', color='gray', edgecolor='black', linewidth=newwidth)

# Labels and styling
ax.set_ylabel("Distribution (%) of \ndead and long reuse pages", fontsize=16)
ax.set_xticks(x_positions)
ax.set_xticklabels(workloads, rotation=45, ha="right", fontsize=16)
ax.tick_params(axis='y', labelsize=16)
ax.spines["top"].set_visible(False)
ax.spines["right"].set_visible(False)

# Y-axis in percentage
ax.set_yticks(np.arange(0, 101, 20))
ax.set_yticklabels([f'{y}%' for y in range(0, 101, 20)], fontsize=16)

# Legend
ax.legend(loc='upper center', bbox_to_anchor=(0.5, 1.18), ncol=4, frameon=False, fontsize=16)

# Final layout
plt.tight_layout()
plt.savefig("NewReadWriteDeadVsAssociative.pdf", format="pdf", bbox_inches="tight")
plt.show()
