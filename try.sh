#!/bin/bash

# Set input folders
input_folder="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/"
input_folder2="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/largeSizeTraces/"
input_folder3="/home/waqar/Downloads/MSR_SimpleSSD/MSR1/mySystorTraces/"

input_files=()
for folder in "$input_folder" ; do  # "$input_folder2" "$input_folder3"
    if [ -d "$folder" ]; then
        for file in "$folder"*; do
            input_files+=("$file")
        done
    else
        echo "Warning: Folder $folder does not exist or is inaccessible."
    fi
done
#input_files=("web_0.txt")
new_eviction_policy="0"
cacheEviction="2"
fill_ratio="0.93"
invalid_ratio="0.0"
gc="0.03"
RamSize="67108864"

for reuseDistance in "8192" ; do
    output_folder="/home/waqar/Downloads/readBypasingwork/ReuseDistance/runForBypassPercentage/comparision3/readBypassingWithReuseDistance_After/"
    mkdir -p "$output_folder"

    for input_file in "${input_files[@]}"; do
        filename=$(basename "$input_file")
        # Update the configuration file with the current input file name and settings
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
        make -j9

        # Run the program
        ./simplessd-standalone ./config/sample.cfg ./simplessd/config/sample.cfg ./result > "$output_folder/$filename" &
        sleep 2
    done

    wait
done