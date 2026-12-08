#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>

using namespace std;

void analyze_dataset(const char* filename, const char* name, int number) {
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) {
        cerr << "Failed to open file: " << filename << endl;
        return;
    }

    unordered_map<string, int> flow_counts;
    char buf[15];
    int package_num = 0;

    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        flow_counts[string(buf, 13)]++;
        package_num++;
    }
    fclose(file_stream);

    cout << "\n===== " << name << " =====" << endl;
    cout << "Total packets processed: " << package_num << endl;
    cout << "Total distinct flows: " << flow_counts.size() << endl;

    vector<int> frequencies;
    for (auto const& [flow, count] : flow_counts) {
        frequencies.push_back(count);
    }

    sort(frequencies.begin(), frequencies.end(), greater<int>());

    int top_1_percent_count = max(1, (int)(frequencies.size() * 0.01));
    long long top_1_percent_packets = 0;
    
    for (int i = 0; i < top_1_percent_count; ++i) {
        top_1_percent_packets += frequencies[i];
    }

    cout << "Top 1% flows count: " << top_1_percent_count << endl;
    cout << "Threshold frequency for top 1% (at index " << top_1_percent_count - 1 << "): " << frequencies[top_1_percent_count - 1] << endl;
    cout << "Total packets in top 1% flows: " << top_1_percent_packets << endl;
    cout << "Percentage of packets in top 1% flows: " << (double)top_1_percent_packets / package_num * 100 << "%" << endl;
}

int main() {
    const int number = 3000000;
    analyze_dataset("d:\\Borrow\\pyramid_denoise\\caida18.dat", "caida18", number);
    analyze_dataset("d:\\Borrow\\Denoising_plugin\\data\\caida16-4.dat", "caida16-4", number);
    analyze_dataset("d:\\Borrow\\Denoising_plugin\\data\\caida19.dat", "caida19", number);

    return 0;
}
