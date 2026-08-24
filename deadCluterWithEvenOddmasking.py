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

# Ensure integer type
df["address"] = df["address"].astype(np.uint64)

# Function to count set bits in even and odd positions
def count_even_odd_bits(num):
    even_mask = 0xAAAAAAAAAAAAAAAA  # bits at positions 1, 3, 5, ...
    odd_mask  = 0x5555555555555555  # bits at positions 0, 2, 4, ...
    even_bits = bin(num & even_mask).count("1")  # Odd bit positions in binary index terms
    odd_bits  = bin(num & odd_mask).count("1")   # Even bit positions
    return odd_bits, even_bits  # x = even pos count, y = odd pos count

# Apply function
df[["x", "y"]] = df["address"].apply(lambda a: pd.Series(count_even_odd_bits(a)))

# Dead & live pages
dead_pages = df[df["accesscount"] == 1]
live_pages = df[df["accesscount"] > 1]

# Plot
plt.figure(figsize=(8, 8))
plt.scatter(dead_pages["x"], dead_pages["y"], c='red', s=1, label="Dead")
plt.scatter(live_pages["x"], live_pages["y"], c='blue', s=1, label="Live")
plt.legend()
plt.xlabel("Count of bits at even positions")
plt.ylabel("Count of bits at odd positions")
plt.title("LBA Clusters (Dead vs Live Pages) - Even/Odd Bit Counts")

# Save & show
plt.savefig("lba_clusters_even_odd_bits.png", dpi=300)
plt.show()
