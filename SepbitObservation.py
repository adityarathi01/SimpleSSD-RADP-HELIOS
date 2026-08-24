import os
import argparse
import numpy as np
import matplotlib.pyplot as plt
from collections import defaultdict

# ========================
# Utility Functions
# ========================
def make_cdf(data):
    """Compute x, y for CDF from numeric array"""
    if len(data) == 0:
        return np.array([]), np.array([])
    sorted_data = np.sort(data)
    yvals = np.arange(1, len(sorted_data) + 1) / len(sorted_data) * 100
    return sorted_data, yvals


def plot_cdf(data_groups, xlabel, ylabel, title, out_path):
    """Plot multiple cumulative lines"""
    plt.figure(figsize=(6, 4))
    for label, data in data_groups.items():
        if len(data) == 0:
            continue
        x, y = make_cdf(np.array(data))
        plt.plot(x, y, label=label)
    plt.xlabel(xlabel)
    plt.ylabel(ylabel)
    plt.title(title)
    plt.legend()
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.tight_layout()
    plt.savefig(out_path)
    plt.close()
    print(f"Saved: {out_path}")


# ========================
# Observation Computations
# ========================
def compute_observations(trace_data, total_unique_lpn):
    """
    trace_data: dict[lpn] = list of req_ids
    """
    # Sort writes per LPN
    for lpn in trace_data:
        trace_data[lpn].sort()

    # Lifespans (differences between consecutive writes)
    lifespans = []
    for reqs in trace_data.values():
        if len(reqs) > 1:
            diffs = np.diff(reqs)
            lifespans.extend(diffs)

    if not lifespans:
        return None, None, None

    lifespans = np.array(lifespans)
    total_pages = total_unique_lpn
    wss = total_pages  # working set size (same as total pages observed)

    # Observation 1: % of short lifespans within <fraction of WSS
    obs1_groups = {}
    for frac, label in zip([0.1, 0.2, 0.4, 0.8], ["<10% WSS", "<20% WSS", "<40% WSS", "<80% WSS"]):
        threshold = frac * wss
        short_lifes = [l for l in lifespans if l < threshold]
        obs1_groups[label] = short_lifes

    # Observation 2: CVs for top frequently updated pages
    update_counts = {lpn: len(reqs) for lpn, reqs in trace_data.items()}
    sorted_lpns = sorted(update_counts, key=update_counts.get, reverse=True)
    obs2_groups = {}
    total_lpns = len(sorted_lpns)
    top_groups = [("Top 1%", 0.01), ("Top 1-5%", 0.05), ("Top 5-10%", 0.10), ("Top 10-20%", 0.20)]

    for label, frac in top_groups:
        if label == "Top 1%":
            top_lpns = sorted_lpns[:int(frac * total_lpns)]
        elif label == "Top 1-5%":
            top_lpns = sorted_lpns[int(0.01 * total_lpns):int(0.05 * total_lpns)]
        elif label == "Top 5-10%":
            top_lpns = sorted_lpns[int(0.05 * total_lpns):int(0.10 * total_lpns)]
        elif label == "Top 10-20%":
            top_lpns = sorted_lpns[int(0.10 * total_lpns):int(0.20 * total_lpns)]

        cvs = []
        for lpn in top_lpns:
            reqs = trace_data[lpn]
            if len(reqs) > 1:
                diffs = np.diff(reqs)
                mean, std = np.mean(diffs), np.std(diffs)
                if mean > 0:
                    cvs.append(std / mean)
        obs2_groups[label] = cvs

    # Observation 3: Rarely updated pages (lifespan normalized)
    normalized = lifespans / np.mean(lifespans)
    obs3_groups = {}
    bins = {
        "<0.5x": normalized[normalized < 0.5],
        "0.5-1x": normalized[(normalized >= 0.5) & (normalized < 1.0)],
        "1-1.5x": normalized[(normalized >= 1.0) & (normalized < 1.5)],
        "1.5-2x": normalized[(normalized >= 1.5) & (normalized < 2.0)],
        ">2x": normalized[normalized >= 2.0],
    }
    for label, values in bins.items():
        obs3_groups[label] = values

    return obs1_groups, obs2_groups, obs3_groups


# ========================
# Main
# ========================
def main():
    parser = argparse.ArgumentParser(description="Compute SePBIT-style observations (normalized per page).")
    parser.add_argument("--trace_dir", required=True, help="Directory with LPN trace files")
    parser.add_argument("--outdir", required=True, help="Directory to save output plots")
    args = parser.parse_args()

    os.makedirs(args.outdir, exist_ok=True)

    all_obs1, all_obs2, all_obs3 = defaultdict(list), defaultdict(list), defaultdict(list)

    for fname in os.listdir(args.trace_dir):
        if not fname.endswith(".txt"):
            continue

        print(f"Processing: {fname}")
        trace_path = os.path.join(args.trace_dir, fname)

        trace_data = defaultdict(list)
        with open(trace_path) as f:
            for line in f:
                parts = line.strip().split()
                if len(parts) < 2:
                    continue
                lpn = int(parts[0])
                reqs = list(map(int, parts[1:]))
                trace_data[lpn].extend(reqs)

        obs1, obs2, obs3 = compute_observations(trace_data, len(trace_data))
        if not (obs1 and obs2 and obs3):
            continue

        for k, v in obs1.items():
            all_obs1[k].extend(v)
        for k, v in obs2.items():
            all_obs2[k].extend(v)
        for k, v in obs3.items():
            all_obs3[k].extend(v)

    # ========================
    # Final Plots (Cumulative)
    # ========================
    plot_cdf(
        all_obs1,
        "% of User-Written Blocks",
        "Cumulative (%)",
        "Observation 1: Short Lifespans (<fraction of WSS)",
        os.path.join(args.outdir, "Observation1_CDF.png")
    )

    plot_cdf(
        all_obs2,
        "CVs",
        "Cumulative (%)",
        "Observation 2: CVs of Lifespans of Frequently Updated Pages",
        os.path.join(args.outdir, "Observation2_CDF.png")
    )

    plot_cdf(
        all_obs3,
        "Percentage (%)",
        "Cumulative (%)",
        "Observation 3: Rarely Updated Pages with Different Lifespans",
        os.path.join(args.outdir, "Observation3_CDF.png")
    )


if __name__ == "__main__":
    main()
