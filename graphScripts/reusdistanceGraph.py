import matplotlib.pyplot as plt
import numpy as np
from matplotlib.ticker import LogFormatterSciNotation

# Data for benchmarks
reuse_distances = np.array([10, 50, 100, 200, 500, 1000, 2000, 10000, 20000, 50000, 100000, 500000])

# usr_0 (Short reuse distance benchmark)
cdf_src1_0 = np.array([0.000118638, 0.00355914, 0.00500653, 0.0084233, 0.0185787, 0.05, 0.140444, 0.323977, 0.426883, 0.593736, 0.67936, 1])

# prxy_0 (Long reuse distance benchmark)
cdf_prxy_0 = np.array([0.430649, 0.457831, 0.467387, 0.478331, 0.606477, 0.7, 0.751494, 0.766609, 0.929643, 0.990153, 0.999773, 1])

# Plot the CDF curves
plt.figure(figsize=(12, 4), dpi=300)

# Add background color starting from x=100
plt.axvspan(xmin=0, xmax=127, facecolor='lightgreen', alpha=0.3)

plt.axvspan(128, 1000000, facecolor='gray', alpha=0.3)

# Plot curves
plt.plot(reuse_distances, cdf_src1_0, marker='o', linestyle='-', label='src1_0 (Long Reuse)')
plt.plot(reuse_distances, cdf_prxy_0, marker='s', linestyle='--', label='prxy_0 (Short Reuse)')

# Set x-axis to log scale
plt.xscale("log")

# Format x-axis ticks
plt.gca().xaxis.set_major_formatter(LogFormatterSciNotation())
xticks = [10, 100, 1000, 10000, 100000, 500000, 1000000]
plt.xticks(xticks)

# Highlight points
highlight_points = [10, 100, 1000, 10000]
highlight_logs = np.array(highlight_points)
usr_0_cdf_values = np.interp(highlight_logs, reuse_distances, cdf_src1_0)
prxy_0_cdf_values = np.interp(highlight_logs, reuse_distances, cdf_prxy_0)

# Vertical lines + annotation
for i, x_val in enumerate(highlight_logs):
    plt.axvline(x=x_val, color='r', linestyle='dashed', alpha=0.7)
    plt.text(x_val, usr_0_cdf_values[i] - 0.04, f"{usr_0_cdf_values[i]:.2f}", color='blue', ha='right')
    plt.text(x_val, prxy_0_cdf_values[i] + 0.02, f"{prxy_0_cdf_values[i]:.2f}", color='green', ha='right')

# Axis labels
plt.ylabel("Cumulative Distribution\nFunction (CDF)", fontsize=16)
plt.xticks(fontsize=16)
plt.yticks(fontsize=16)

# Remove top and right spines
ax = plt.gca()
ax.spines['top'].set_visible(False)
ax.spines['right'].set_visible(False)

# Legend and layout
ax.legend(loc='upper center', bbox_to_anchor=(0.5, 1.18), ncol=4, frameon=False, fontsize=16)

plt.tight_layout()
plt.savefig("reuse_distance_cdf.pdf", format="pdf", bbox_inches="tight", dpi=300)
plt.show()
