import pandas as pd
from scipy.stats import pearsonr

# Read your dumped CSV
df = pd.read_csv("/home/waqar/MLCache/ESL/SimpleSSD-Standalone/regionSummary.csv")

# Get DoA ratios in order of regionID
ratios = df.sort_values("regionID")["DoARatio"].values

# Create neighbor pairs
x = ratios[:-1]   # all except last
y = ratios[1:]    # all except first

# Pearson correlation between consecutive neighbors
corr, _ = pearsonr(x, y)
print("Neighbor correlation:", corr)
