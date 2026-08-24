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

# Clean and ensure numeric type
df["address"] = pd.to_numeric(df["address"], errors="coerce").astype(np.int64)
df["accesscount"] = pd.to_numeric(df["accesscount"], errors="coerce").astype(np.int64)

# Now bit-slicing works
df["x"] = df["address"] & 0xFFF
df["y"] = (df["address"] >> 12) & 0xFFF

# Dead & live pages
dead_pages = df[df["accesscount"] == 1]
live_pages = df[df["accesscount"] > 1]

# Heatmap approach
heatmap_data = np.zeros((4096, 4096))
for _, row in dead_pages.iterrows():
    heatmap_data[row["y"], row["x"]] += 1

plt.figure(figsize=(10, 8))
plt.imshow(heatmap_data, cmap="hot", interpolation="nearest", origin="lower")
plt.colorbar(label="Dead page count")
plt.xlabel("X (Lower 12 bits)")
plt.ylabel("Y (Upper 12 bits)")
plt.title("Dead Page Heatmap")
plt.savefig("dead_page_heatmap.png", dpi=300)
plt.show()
