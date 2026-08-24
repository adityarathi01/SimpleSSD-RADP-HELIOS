import numpy as np
import matplotlib.pyplot as plt

# Workload names
workloads = ["LUN_1", "LUN_2", "LUN_5", "LUN_7", "hm_0", "prn_0", "prn_1", "proj_0", "prxy_0", "prxy_1",
             "src1_2", "stg_0", "ts_0", "usr_0", "web_0","AVG"]

# Data: (ReadDead%, ReadAsso%, WriteDead%, WriteAsso%)
data = [
    (77.38, 22.62, 73.41, 26.59),
    (53.11, 46.89, 62.29, 37.71),
    (66.89, 33.11, 59.81, 40.19),
    (71.55, 28.45, 78.10, 21.90),
    (10.04, 89.96, 8.24, 91.76),
    (35.27, 64.73, 45.23, 54.77),
    (32.87, 67.13, 46.09, 53.91),
    (28.27, 71.73, 7.64, 92.36),
    (14.07, 85.93, 5.44, 94.56),
    (0.25, 99.75, 21.81, 78.19),
    (35.81, 64.19, 2.45, 97.55),
    (84.30, 15.70, 4.62, 95.38),
    (9.73, 90.27, 29.13, 70.87),
    (11.09, 88.91, 8.73, 91.27),
    (40.61, 59.39, 4.68, 95.32),
    (38.08, 61.92, 30.51, 69.49),
]

read_dead = [x[0] for x in data]
read_asso = [x[1] for x in data]
write_dead = [x[2] for x in data]
write_asso = [x[3] for x in data]

# Plot configuration
num_workloads = len(workloads)
gap = 0.5  # Space between workload groups
x_positions = np.linspace(0, num_workloads * (1 + gap), num_workloads)
width = 0.6
newwidth = 1.5

fig, ax = plt.subplots(figsize=(12, 4))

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
plt.savefig("ReadWriteDeadVsAssociative.pdf", format="pdf", bbox_inches="tight")
plt.show()
