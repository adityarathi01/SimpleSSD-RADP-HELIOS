import os
import re

def get_stats(content, section_title, patterns):
    # Find the section
    start_idx = content.find(section_title)
    if start_idx == -1:
        return None
    
    # Take the next 1500 characters
    section_text = content[start_idx:start_idx+1500]
    
    results = {}
    found_any = False
    for key, regex in patterns.items():
        m = re.search(regex, section_text)
        if m:
            results[key] = float(m.group(1))
            found_any = True
        else:
            results[key] = 0.0
            
    return results if found_any else None

def parse_all_logs(base_dir):
    summary = []
    
    # Patterns for Heterogeneity
    h_patterns = {
        "H_1K_10K": r"1K - 10K\s+\d+\s+([\d\.]+)%",
        "H_10K_100K": r"10K - 100K\s+\d+\s+([\d\.]+)%",
        "H_GT_100K": r"> 100K\s+\d+\s+([\d\.]+)%"
    }
    
    # Patterns for Motivation
    m_patterns = {
        "M_0_3": r"0-3\s+\d+\s+([\d\.]+)%",
        "M_4_15": r"4-15\s+\d+\s+([\d\.]+)%"
    }
    
    for subdir in sorted(os.listdir(base_dir)):
        log_path = os.path.join(base_dir, subdir, "run.log")
        if not os.path.isfile(log_path): continue
            
        with open(log_path, 'r', errors='ignore') as f:
            content = f.read()
            h = get_stats(content, "Heterogeneity (SpanRatio) Experiment Stats", h_patterns)
            m = get_stats(content, "GC-Aware Motivation Tracker Stats", m_patterns)
            
            if h or m:
                high_span = (h["H_1K_10K"] + h["H_10K_100K"] + h["H_GT_100K"]) if h else 0
                short_life = (m["M_0_3"] + m["M_4_15"]) if m else 0
                
                gc_blocks = "0"
                if "Total GC Blocks Analyzed: " in content:
                    gc_blocks = content.split("Total GC Blocks Analyzed: ")[1].split("\n")[0].strip()

                summary.append({
                    "Trace": subdir,
                    "HighSpan": f"{high_span:.2f}%",
                    "ShortLife": f"{short_life:.2f}%",
                    "GCBlocks": gc_blocks
                })
    return summary

if __name__ == "__main__":
    path = "/home/aditya/WaqarsCopy/30May_RADP_Heterogeneity_updated"
    data = parse_all_logs(path)
    print("| Trace | High Span (>1K) | Short-Life Migrations (<16) | GC Blocks |")
    print("| :--- | :---: | :---: | :---: |")
    for s in data:
        print(f"| {s['Trace']} | {s['HighSpan']} | {s['ShortLife']} | {s['GCBlocks']} |")
