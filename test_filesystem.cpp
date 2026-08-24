
#include <iostream>
#include <filesystem>
#include <vector>
#include <string>

namespace fs = std::filesystem;

int main() {
    std::string folderPath = "/home/waqar/Downloads/MSR_SimpleSSD/MSR1/TracesForDeadOnArrival/AllDoATraces/DataSetForTraining/";

    if (!fs::exists(folderPath) || !fs::is_directory(folderPath)) {
        std::cerr << "Invalid folder: " << folderPath << "\n";
        return 1;
    }

    std::vector<std::string> fileList;

    for (const auto& entry : fs::directory_iterator(folderPath)) {
        if (entry.is_regular_file()) {
            fileList.push_back(entry.path().string());
        }
    }

    std::cout << "--- Files in folder: " << folderPath << " ---\n";
    for (const auto& file : fileList) {
        std::cout << file << "\n";
    }

    return 0;
}
