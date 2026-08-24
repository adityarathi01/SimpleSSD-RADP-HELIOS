import pandas as pd
import numpy as np
import matplotlib.pyplot as plt

# Read file
df = pd.read_csv(
    "/home/waqar/MLCache/deadOrAliveAccessPerFile/prn_0.txt",
    header=None,
    names=["address", "accesscount"],
    sep=",",
    engine="python"
)

# Ensure integer type (NumPy int64 for bit operations)
df["address"] = df["address"].astype(np.int64)

# Bit slicing
df["x"] = df["address"] & 0xFFF
df["y"] = (df["address"] // (1 << 12)) & 0xFFF  # same as >> 12

# Dead & live pages
dead_pages = df[df["accesscount"] == 1]
live_pages = df[df["accesscount"] > 1]

# Plot
plt.figure(figsize=(8, 8))
plt.scatter(dead_pages["x"], dead_pages["y"], c='red', s=1, label="Dead")
plt.scatter(live_pages["x"], live_pages["y"], c='blue', s=1, label="Live")
plt.legend()
plt.xlabel("X (Lower 12 bits)")
plt.ylabel("Y (Upper 12 bits)")
plt.title("LBA Clusters (Dead vs Live Pages)")

# Save & show
plt.savefig("lba_clusters.png", dpi=300)
plt.show()
