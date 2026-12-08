// 多次平均版本的相邻大流去噪实验
// - 运行多次取平均，减少随机性
#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cmath>
#include "params.h"
#include "sketch.h"
#include "cmsketch.h"
#include "bobhash.h"
#include "borrow.h"
#include <chrono>
#include <iomanip>
#include <set>

using namespace std;

char insert[30000000 + 30000000 / 5][15];

// 计算ARE
double calculate_are(int real, int estimate) {
    if (real == 0) return 0;
    return abs((double)estimate - real) / real;
}

vector<pair<string, int>> find_top_flows(const unordered_map<string, int>& ground_truth) {
    vector<pair<string, int>> flows(ground_truth.begin(), ground_truth.end());
    sort(flows.begin(), flows.end(),
        [](const pair<string, int>& a, const pair<string, int>& b) {
            return a.second > b.second;
        });
    return flows;
}

int main() {
    double theta = 5.0;
    int arr = 4;
    int num_packets = 5000000;
    int num_runs = 5;  // 运行5次取平均
    vector<double> mem_kb_values = {200, 400, 600, 800, 1000};
    
    cout << "================================================" << endl;
    cout << "Adjacent Heavy Flow Denoise - Avg Version" << endl;
    cout << "Theta=" << theta << ", " << num_runs << " runs, Packets=" << num_packets << endl;
    cout << "================================================" << endl;
    
    // 读取数据
    unordered_map<string, int> ground_truth;
    const char* filename_data = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename_data, "rb");
    if (!file_stream) { 
        cerr << "ERROR: Could not open data file" << endl; 
        return 1; 
    }
    
    int package_num = 0;
    while(fread(insert[package_num], 13, 1, file_stream) && package_num < num_packets)
    {
        ground_truth[string(insert[package_num], 13)]++;
        package_num++;
    }
    fclose(file_stream);
    
    vector<pair<string, int>> all_flows = find_top_flows(ground_truth);
    vector<pair<string, int>> top10_flows(all_flows.begin(), all_flows.begin() + 10);
    
    cout << "Data loaded. " << package_num << " packets, " << ground_truth.size() << " distinct flows." << endl;
    
    ofstream result_file("adjacent_heavy_specific_avg_results.txt");
    result_file << "Adjacent Heavy Flow Denoise (Avg over " << num_runs << " runs)" << endl;
    result_file << "Theta=" << theta << endl << endl;
    result_file << "Top 10 Flows:" << endl;
    for (int i = 0; i < 10; i++) {
        result_file << "  [" << (i+1) << "] Count: " << top10_flows[i].second << endl;
    }
    result_file << endl;
    
    cout << endl << "=== Running " << num_runs << " times for each memory ===" << endl;
    cout << setw(12) << "Mem (KB)" << setw(18) << "Orig ARE" << setw(18) << "Denoise ARE" 
         << setw(18) << "Improvement (%)" << endl;
    cout << "--------------------------------------------------------------------------------" << endl;
    
    for (double mem_kb : mem_kb_values) {
        double total_orig_are = 0, total_denoise_are = 0;
        
        for (int run = 0; run < num_runs; run++) {
            // 1. 原始
            CMSketch* sketch_orig = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
            for (int i = 0; i < package_num; i++) {
                sketch_orig->borrow_insert(insert[i], 1);
            }
            double orig_are = 0;
            for (int i = 0; i < 10; i++) {
                int real = top10_flows[i].second;
                int est = sketch_orig->borrow_query(top10_flows[i].first.c_str());
                orig_are += calculate_are(real, est);
            }
            orig_are /= 10;
            total_orig_are += orig_are;
            delete sketch_orig;
            
            // 2. 去噪
            CMSketch* sketch_denoise = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
            for (int i = 0; i < package_num; i++) {
                sketch_denoise->borrow_insert(insert[i], 1);
            }
            double denoise_are = 0;
            for (int i = 0; i < 10; i++) {
                int real = top10_flows[i].second;
                int est = sketch_denoise->borrow_query_with_noise(top10_flows[i].first.c_str(), theta);
                denoise_are += calculate_are(real, est);
            }
            denoise_are /= 10;
            total_denoise_are += denoise_are;
            delete sketch_denoise;
        }
        
        double avg_orig = total_orig_are / num_runs;
        double avg_denoise = total_denoise_are / num_runs;
        double improvement = (avg_orig - avg_denoise) / avg_orig * 100;
        
        cout << setw(10) << (int)mem_kb << "KB" 
             << fixed << setprecision(4)
             << setw(18) << avg_orig 
             << setw(18) << avg_denoise 
             << setw(16) << improvement << "%" << endl;
        
        result_file << "Memory: " << (int)mem_kb << " KB" << endl;
        result_file << "  Avg Original: " << avg_orig << endl;
        result_file << "  Avg Denoise:  " << avg_denoise << endl;
        result_file << "  Improvement:  " << improvement << "%" << endl << endl;
    }
    
    result_file << endl << "Experiment complete!" << endl;
    result_file.close();
    
    cout << endl << "Results saved to: adjacent_heavy_specific_avg_results.txt" << endl;
    return 0;
}
