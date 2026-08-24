import matplotlib.pyplot as plt
import numpy as np

# Trace files in the desired order
trace_files = [
    "LUN_1", "LUN_2", "LUN_3", "LUN_4", "LUN_5", "LUN_6", "LUN_7", "hm_0",
    "prn_0", "prn_1", "proj_0", "proj_1", "proj_2", "prxy_0", "prxy_1", 
    "src1_0", "src1_2", "src2_1", "stg_0", "ts_0", "usr_0", "usr_1", "usr_2", "web_0", "AVG"
]

# Data from your table
my_approach_vals = [
    1929919, 5355850, 5801059, 4702451, 6245797, 7947018, 3248455, 1775165,
    1974519, 5956169, 1263190, 8940905, 9905524, 153908, 1554491,
    9918784, 625243, 9675172, 1722290, 411572, 1723875, 9743733, 8871112, 4141735
]

optimal_vals = [
    1950731, 5344573, 5771104, 4666963, 6267508, 7976972, 3246977, 1765494,
    1990306, 6244674, 1320226, 8905186, 9887257, 226342, 2391461,
    9919464, 654115, 9674709, 1718870, 367445, 1688459, 9738568, 8804582, 4069953
]

# Add AVG values
my_approach_vals.append(np.mean(my_approach_vals))
optimal_vals.append(np.mean(optimal_vals))

# Bar positioning
x = np.arange(len(trace_files))
width = 0.35

fig, ax = plt.subplots(figsize=(16, 4))
newwidth = 1.5

# Bars
ax.bar(x - width/2, optimal_vals, width, label="Optimal", color="#729FCF", edgecolor="black", linewidth=newwidth)
ax.bar(x + width/2, my_approach_vals, width, label="WriteSaver", color="#E8A87C", edgecolor="black", linewidth=newwidth)

# X-axis labels
ax.set_xticks(x)
ax.set_xticklabels(trace_files, rotation=45, ha="right", fontsize=16)

# Y-axis
ax.set_ylabel("Read Bypass Counter", fontsize=16)
ax.tick_params(axis='y', labelsize=16)
ax.set_yticklabels([f'{int(i/1e6)}M' for i in ax.get_yticks()])  # Format in Millions

# Grid & spines
ax.spines["top"].set_visible(False)
ax.spines["right"].set_visible(False)

# Legend
ax.legend(loc='upper center', bbox_to_anchor=(0.5, 1.18), ncol=2, frameon=False, fontsize=16)

plt.tight_layout()
plt.savefig("cacheBypassComparison.pdf", format="pdf", bbox_inches="tight")
plt.show()
