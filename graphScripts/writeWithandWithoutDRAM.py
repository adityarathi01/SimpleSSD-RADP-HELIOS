import numpy as np
import matplotlib.pyplot as plt

# New Workloads Order
workloads = ["50H", "50L", "60H", "60L", "70H", "70L", "80H", "80L", "85H", "85L",
             "hm_0", "LUN_A", "LUN_B", "LUN_C", "prn_0", "proj_0", "src1_2", "usr_0", "web_0", "AVG"]

# Original Data (before reordering)
original_order = ["LUN_A", "LUN_B", "LUN_C", "hm_0", "prn_0", "proj_0", "src1_2", "usr_0", "web_0",
                  "50H", "50L", "60H", "60L", "70H", "70L", "80H", "80L", "85H", "85L"]

gc_writes_wo_dram = [2767574, 32751108, 6009061, 6408228, 14530547, 4038661, 1669360, 1130227, 1395175,
                      11802524, 12659062, 16562745, 16360880, 15517128, 16565343, 16492580, 16631233, 16360006, 16434050]

host_writes_wo_dram = [1551466, 5000019, 2513799, 5000002, 5000023, 5000023, 5000002, 3491328, 3186736,
                        4124975, 4120817, 5000005, 5000003, 5000004, 5000001, 5000002, 5000004, 5000006, 5000008]

gc_writes_w_dram = [782961, 8129630, 3310686, 3110085, 3095957, 3128320, 311517, 152733, 209672,
                     3699739, 9253993, 10347852, 12753126, 4456270, 11880612, 7742080, 10671634, 7217806, 12022855]

host_writes_w_dram = [722969, 2225875, 1538040, 2249334, 1597922, 2437649, 1851860, 890464, 970191,
                       1801416, 3332376, 3615240, 4225267, 2027939, 3976355, 2938705, 3684853, 2805193, 4027116]

# Reordering data to match new workloads order
def reorder_data(original_order, new_order, data):
    order_map = {w: i for i, w in enumerate(original_order)}
    return [data[order_map[w]] for w in new_order if w in order_map]

gc_writes_wo_dram = reorder_data(original_order, workloads[:-1], gc_writes_wo_dram)
host_writes_wo_dram = reorder_data(original_order, workloads[:-1], host_writes_wo_dram)
gc_writes_w_dram = reorder_data(original_order, workloads[:-1], gc_writes_w_dram)
host_writes_w_dram = reorder_data(original_order, workloads[:-1], host_writes_w_dram)

# Compute AVG values
gc_writes_wo_dram.append(np.mean(gc_writes_wo_dram))
host_writes_wo_dram.append(np.mean(host_writes_wo_dram))
gc_writes_w_dram.append(np.mean(gc_writes_w_dram))
host_writes_w_dram.append(np.mean(host_writes_w_dram))

# Bar Chart
num_workloads = len(workloads)
gap = 0.5  # Space between workload groups
x_positions = np.linspace(0, num_workloads * (1 + gap), num_workloads)

width = 0.6  # Reduced width for more space between bars

fig, ax = plt.subplots(figsize=(14, 4))
newwidth = 1.5

# Stacked Bars for W/o DRAM Cache (More space added)
ax.bar(x_positions -0.25, gc_writes_wo_dram, width, label=' GC Writes \n(W/o DRAM $)', color='#729FCF', edgecolor='black', hatch='', linewidth=newwidth)
ax.bar(x_positions - 0.25, host_writes_wo_dram, width, bottom=gc_writes_wo_dram, label=' Host Writes \n(W/o DRAM $)', color='#9A66C6', edgecolor='black', hatch='', linewidth=newwidth)

# Stacked Bars for W DRAM Cache (More space added)
ax.bar(x_positions + 0.35, gc_writes_w_dram, width, label=' GC Writes \n(W DRAM $)', color='#E8A87C', edgecolor='black', hatch='', linewidth=newwidth)
ax.bar(x_positions + 0.35, host_writes_w_dram, width, bottom=gc_writes_w_dram, label=' Host Writes \n(W DRAM $)', color='gray', edgecolor='black', hatch='', linewidth=newwidth) 

# Labels and Formatting
ax.set_xlabel("")
ax.set_ylabel("Flash memory\n write count", fontsize=14)
ax.set_title("")
ax.set_xticks(x_positions)
ax.set_xticklabels(workloads, rotation=45, ha="right", fontsize=14)
ax.tick_params(axis='y', labelsize=14)  # Increase font size of y-ticks
ax.spines["top"].set_visible(False)
ax.spines["right"].set_visible(False)

# Set Y-axis ticks starting from 0 to 5M with 1M step
y_ticks = np.arange(0, 40000001, 10000000)
ax.set_yticks(y_ticks)
ax.set_yticklabels([f'{int(y/1e6)}M' for y in y_ticks], fontsize=14)  # Convert to Million format

# Move legend to top
ax.legend(loc='upper center', bbox_to_anchor=(0.5, 1.21), ncol=4, frameon=False, fontsize=12)

plt.tight_layout()
plt.savefig("dramWritesVsNoDramNew.pdf", format="pdf", bbox_inches="tight")
plt.show()
