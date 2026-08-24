import pandas as pd
import matplotlib.pyplot as plt

# Define the data
data = {
    "TraceFile": [
        "LUN_1", "LUN_2", "LUN_3", "LUN_4", "LUN_5", "LUN_6", "LUN_7",
        "hm_0", "prn_0", "prn_1", "proj_0", "proj_1", "proj_2",
        "prxy_0", "prxy_1", "src1_0", "src1_2", "src2_1",
        "stg_0", "ts_0", "usr_0", "usr_1", "usr_2", "web_0", "AVG"
    ],
    "Write": [
        97.90, 95.81, 97.45, 96.81, 96.14, 94.85, 98.79,
        96.99, 98.61, 79.46, 99.16, 96.99, 99.62,
        98.63, 99.20, 89.03, 99.69, 95.97,
        98.80, 98.44, 93.70, 83.15, 95.32, 90.70, 95.47
    ],
    "Read": [
        99.41, 98.38, 99.24, 99.43, 98.57, 99.17, 99.39,
        93.24, 97.33, 89.48, 95.56, 99.99, 100.00,
        88.73, 98.05, 100.00, 96.21, 99.96,
        95.72, 69.75, 92.04, 99.87, 99.99, 96.79, 96.09
    ]
}
# Convert to DataFrame
df = pd.DataFrame(data)

# Plotting
plt.figure(figsize=(16, 4))
bar_width = 0.35
x = range(len(df["TraceFile"]))  
newwidth = 1.5

plt.bar(x, df["Read"], width=bar_width, label="Read Requests ", color='#729FCF', edgecolor='black', linewidth=newwidth)
plt.bar([i + bar_width for i in x], df["Write"], width=bar_width, label="Write Requests ", color='#E8A87C', edgecolor='black', linewidth=newwidth)
# Bars
# plt.bar(x, df["Write"], width=bar_width, label="Write Requests ", color='#729FCF', edgecolor='black', linewidth=newwidth)
# plt.bar([i + bar_width for i in x], df["Read"], width=bar_width, label="Read Requests ", color='#E8A87C', edgecolor='black', linewidth=newwidth)

# Labels and Ticks
plt.ylabel("Request (%) with \n no reuse in cache", fontsize=16)
plt.xticks([i + bar_width / 2 for i in x], df["TraceFile"], rotation=45, fontsize=16)
plt.ylim(60, 100)
plt.yticks(range(60, 101, 10), fontsize=16)

# Horizontal grid lines
#plt.grid(axis='y', linestyle='-', color='black',alpha=0.5)

# Border and Legend
ax = plt.gca()
ax.spines['top'].set_visible(False)
ax.spines['right'].set_visible(False)
plt.legend(loc='upper center', bbox_to_anchor=(0.5, 1.21), ncol=4, frameon=False, fontsize=16)

# Save & Show
plt.tight_layout()
plt.savefig("optimalBypassing.pdf", format="pdf", bbox_inches="tight", dpi=600)
plt.show()