// 完全符合要求的相邻大流去噪实验
// - Theta固定为5
// - 内存：200, 400, 600, 800, 1000 KB
// - 只关注相邻大流的ARE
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

// 查找Top-10大流
vector<pair<string, int>> find_top_flows(const unordered_map<string, int>& ground_truth) {
    vector<pair<string, int>> flows(ground_truth.begin(), ground_truth.end());
    sort(flows.begin(), flows.end(),
        [](const pair<string, int>& a, const pair<string, int>& b) {
            return a.second > b.second;
        });
    return flows;
}

int main() {
    // 实验配置
    double theta = 5.0;  // 固定Theta为5
    int arr = 4;
    int num_packets = 5000000;
    vector<double> mem_kb_values = {200, 400, 600, 800, 1000};
    
    cout << "================================================" << endl;
    cout << "Adjacent Heavy Flow Denoise - Theta=" << theta << endl;
    cout << "================================================" << endl;
    cout << "Memory: 200, 400, 600, 800, 1000 KB" << endl;
    cout << "Arrays: " << arr << ", Packets: " << num_packets << endl << endl;
    
    // 读取数据
    unordered_map<string, int> ground_truth;
    
    const char* filename_data = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename_data, "rb");
    if (!file_stream) { 
        cerr << "ERROR: Could not open data file: " << filename_data << endl; 
        return 1; 
    }
    cout << "Successfully opened data file." << endl;
    
    int package_num = 0;
    while(fread(insert[package_num], 13, 1, file_stream) && package_num < num_packets)
    {
        ground_truth[string(insert[package_num], 13)]++;
        package_num++;
    }
    fclose(file_stream);
    
    cout << "Data loaded. Packets: " << package_num << ", Distinct flows: " << ground_truth.size() << endl;
    
    vector<pair<string, int>> all_flows = find_top_flows(ground_truth);
    vector<pair<string, int>> top10_flows(all_flows.begin(), all_flows.begin() + 10);
    
    cout << endl << "Top 10 heavy flows (with counts):" << endl;
    for (int i = 0; i < 10; i++) {
        cout << "  [" << (i+1) << "] " << top10_flows[i].second << endl;
    }
    cout << endl;
    
    // 输出结果文件
    ofstream result_file("adjacent_heavy_specific_results.txt");
    result_file << "Adjacent Heavy Flow Denoise Experiment Results - Theta=" << theta << endl;
    result_file << "====================================================================" << endl << endl;
    result_file << "Experimental Parameters:" << endl;
    result_file << "  Theta: " << theta << endl;
    result_file << "  Arrays: " << arr << endl;
    result_file << "  Number of Packets: " << num_packets << endl << endl;
    result_file << "Top 10 Heavy Flows:" << endl;
    for (int i = 0; i < 10; i++) {
        result_file << "  [" << (i+1) << "] Count: " << top10_flows[i].second << endl;
    }
    result_file << endl;
    
    // 表头
    result_file << "=== Results by Memory Size (KB) ===" << endl << endl;
    cout << "=== Running Experiments ===" << endl;
    cout << setw(12) << "Mem (KB)" << setw(15) << "Orig ARE" << setw(15) << "Denoise ARE" 
         << setw(20) << "Improvement (%)" << endl;
    cout << "--------------------------------------------------------------------" << endl;
    
    // 对每个内存大小运行实验
    for (double mem_kb : mem_kb_values) {
        // === 1. 原始Borrow (不去噪) ===
        CMSketch* sketch_orig = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
        for (int i = 0; i < package_num; i++) {
            sketch_orig->borrow_insert(insert[i], 1);
        }
        
        double orig_top10_are = 0;
        for (int i = 0; i < 10; i++) {
            int real = top10_flows[i].second;
            int est = sketch_orig->borrow_query(top10_flows[i].first.c_str());
            orig_top10_are += calculate_are(real, est);
        }
        orig_top10_are /= 10;
        delete sketch_orig;
        
        // === 2. 带去噪的Borrow ===
        CMSketch* sketch_denoise = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
        for (int i = 0; i < package_num; i++) {
            sketch_denoise->borrow_insert(insert[i], 1);
        }
        
        double denoise_top10_are = 0;
        for (int i = 0; i < 10; i++) {
            int real = top10_flows[i].second;
            int est = sketch_denoise->borrow_query_with_noise(top10_flows[i].first.c_str(), theta);
            denoise_top10_are += calculate_are(real, est);
        }
        denoise_top10_are /= 10;
        delete sketch_denoise;
        
        double improvement = (orig_top10_are - denoise_top10_are) / orig_top10_are * 100;
        
        // 输出
        cout << setw(10) << (int)mem_kb << "KB" 
             << fixed << setprecision(4)
             << setw(15) << orig_top10_are 
             << setw(15) << denoise_top10_are 
             << setw(18) << improvement << "%" << endl;
        
        result_file << "Memory: " << (int)mem_kb << " KB" << endl;
        result_file << "  Original Top-10 ARE: " << orig_top10_are << endl;
        result_file << "  Denoise  Top-10 ARE: " << denoise_top10_are << endl;
        result_file << "  Improvement: " << improvement << "%" << endl << endl;
    }
    
    result_file << endl << "Experiment complete!" << endl;
    result_file.close();
    
    cout << endl << "Results saved to: adjacent_heavy_specific_results.txt" << endl;
    cout << "================================================" << endl;
    
    return 0;
}
