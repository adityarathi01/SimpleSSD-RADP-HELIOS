#!/bin/bash

# Set the path of the input trace file
input_file="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/WriteIntensiveTraces/largeIOTrace/prn_0.txt"

# Check if the input file exists
if [ ! -f "$input_file" ]; then
    echo "Error: Input file $input_file does not exist!"
    exit 1
fi

new_eviction_policy="0"
cacheEviction="2"
fill_ratio="0.93"
invalid_ratio="0.0"
gc="0.03"
RamSize="67108864"
#/home/waqar/Downloads/EDGCJournal/EDGCStats/ShortTestGreedy/ "0.334"
# Outer loop for multiple runs with different RamSize values 134217728
#reuseDistance="0"
#for reuseDistance in "500" ; do
for reuseDistance in "1024"  ; do
    output_folder="/home/waqar/Downloads/readBypasingwork/MinWritesToFlash/ReadCountWriteCountBypass/" #lastt buckt4 NoHotColdAcessCountAndEvictionCountConsecutive greedyTEst128GB
   # output_folder="$reuseDistance/"
    mkdir -p "$output_folder"

    # Loop through each input file  
    for input_file in "${input_files[@]}"; do
        # Extract the filename from the full path
        filename=$(basename "$input_file")
        # Update the configuration file with the current input file name and RamSizewaqa
        sed -i "s#^File = .*#File = $input_file#" config/sample.cfg
        sed -i "351s@^EvictPolicy = .*@EvictPolicy = $new_eviction_policy@" simplessd/config/sample.cfg
        sed -i "336s@^FillRatio = .*@FillRatio = $fill_ratio@" simplessd/config/sample.cfg
        sed -i "341s@^InvalidPageRatio = .*@InvalidPageRatio = $invalid_ratio@" simplessd/config/sample.cfg
        sed -i "358s@^GCThreshold = .*@GCThreshold = $gc@" simplessd/config/sample.cfg
        sed -i "386s@^CacheSize = .*@CacheSize = $RamSize@" simplessd/config/sample.cfg
        sed -i "422s@^EvictPolicy = .*@EvictPolicy = $cacheEviction@" simplessd/config/sample.cfg
        sed -i '86s/\(bool useGhostCache *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '85s/\(bool moveSelectedPagesToCache *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '119s/\(bool cacheBypassing *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '123s/\(bool optimalReplacementPolicyUSed *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i '133s/\(bool useHotColdSaperation *= *\)\(true\)/\1false/' simplessd/icl/global_point.cc
        sed -i "145s/\(long long reuseDistanceClassification *= *\)[^;]*/\1$reuseDistance/" simplessd/icl/global_point.cc
        sed -i '146s/\(bool updateEviction *= *\)\(false\)/\1true/' simplessd/icl/global_point.cc
        # Compile the program
        make

        # Run the program in the background with output redirected to the specific folder
        ./simplessd-standalone ./config/sample.cfg ./simplessd/config/sample.cfg ./result > "$output_folder/$filename" &
        # Wait for some time before starting the next run (you can adjust this time)
        sleep 2
    done

    # Wait for all background processes to finish
    wait
done
