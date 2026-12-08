// 简化的相邻大流去噪实验 - 直接使用CAIDA数据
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

using namespace std;

char insert[30000000 + 30000000 / 5][15];

// 计算ARE
double calculate_are(int real, int estimate) {
    if (real == 0) return 0;
    return abs((double)estimate - real) / real;
}

int main() {
    // 实验配置
    double mem_kb = 200;
    int arr = 4;
    int num_packets = 1000000; // 用100万条数据
    vector<double> thetas = {3.0, 4.0, 5.0, 6.0, 7.0};
    
    cout << "========================================" << endl;
    cout << "Adjacent Heavy Flow Denoise Experiment" << endl;
    cout << "========================================" << endl;
    cout << "Memory: " << mem_kb << " KB, Arrays: " << arr << endl;
    cout << "Number of packets: " << num_packets << endl << endl;
    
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
    
    // 找到所有的大流（前10个最大的流）
    vector<pair<string, int>> flow_counts(ground_truth.begin(), ground_truth.end());
    sort(flow_counts.begin(), flow_counts.end(),
        [](const pair<string, int>& a, const pair<string, int>& b) {
            return a.second > b.second;
        });
    
    cout << endl << "Top 10 heavy flows:" << endl;
    for (int i = 0; i < 10 && i < flow_counts.size(); i++) {
        cout << "  " << flow_counts[i].first << ": " << flow_counts[i].second << endl;
    }
    cout << endl;
    
    // 输出结果文件
    ofstream result_file("adjacent_heavy_denoise_results.txt");
    result_file << "Adjacent Heavy Flow Denoise Experiment Results" << endl;
    result_file << "===========================================" << endl << endl;
    
    // 1. 原始Borrow（没有去噪） - sketch 8
    cout << "Running original Borrow (without denoise)..." << endl;
    CMSketch* sketch_orig = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
    
    // 插入数据
    for (int i = 0; i < package_num; i++) {
        sketch_orig->borrow_insert(insert[i], 1);
    }
    
    // 计算原始Borrow的ARE
    double orig_total_are = 0;
    double orig_heavy_are = 0;
    int orig_heavy_count = 0;
    
    for (const auto& [flow, real_count] : ground_truth) {
        int est = sketch_orig->borrow_query(flow.c_str());
        double are = calculate_are(real_count, est);
        orig_total_are += are;
        
        // 只计算前10个大流的ARE
        bool is_heavy = false;
        for (int i = 0; i < 10; i++) {
            if (flow_counts[i].first == flow) {
                is_heavy = true;
                break;
            }
        }
        if (is_heavy) {
            orig_heavy_are += are;
            orig_heavy_count++;
        }
    }
    orig_total_are /= ground_truth.size();
    orig_heavy_are /= orig_heavy_count;
    
    cout << "Original Borrow - Total ARE: " << orig_total_are << ", Heavy ARE: " << orig_heavy_are << endl;
    delete sketch_orig;
    
    // 2. 带去噪的Borrow - 测试不同的theta
    result_file << "Original Borrow Results:" << endl;
    result_file << "  Total ARE: " << orig_total_are << endl;
    result_file << "  Heavy Flow ARE: " << orig_heavy_are << endl << endl;
    result_file << "Borrow with Denoise Results:" << endl;
    
    cout << endl << "Running Borrow with denoise for different theta..." << endl;
    for (double theta : thetas) {
        cout << "  Theta = " << theta << "... ";
        CMSketch* sketch_denoise = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
        
        // 插入数据
        for (int i = 0; i < package_num; i++) {
            sketch_denoise->borrow_insert(insert[i], 1);
        }
        
        // 计算去噪后的ARE
        double denoise_total_are = 0;
        double denoise_heavy_are = 0;
        
        for (const auto& [flow, real_count] : ground_truth) {
            int est = sketch_denoise->borrow_query_with_noise(flow.c_str(), theta);
            double are = calculate_are(real_count, est);
            denoise_total_are += are;
            
            bool is_heavy = false;
            for (int i = 0; i < 10; i++) {
                if (flow_counts[i].first == flow) {
                    is_heavy = true;
                    break;
                }
            }
            if (is_heavy) {
                denoise_heavy_are += are;
            }
        }
        denoise_total_are /= ground_truth.size();
        denoise_heavy_are /= orig_heavy_count;
        
        double improvement_total = (orig_total_are - denoise_total_are) / orig_total_are * 100;
        double improvement_heavy = (orig_heavy_are - denoise_heavy_are) / orig_heavy_are * 100;
        
        cout << "Done. Total ARE: " << denoise_total_are << " (Improve: " << improvement_total << "% )";
        cout << ", Heavy ARE: " << denoise_heavy_are << " (Improve: " << improvement_heavy << "% )" << endl;
        
        result_file << "  Theta = " << theta << ":" << endl;
        result_file << "    Total ARE: " << denoise_total_are << " (Improvement: " << improvement_total << "%)" << endl;
        result_file << "    Heavy Flow ARE: " << denoise_heavy_are << " (Improvement: " << improvement_heavy << "%)" << endl;
        
        delete sketch_denoise;
    }
    
    result_file << endl << "Experiment complete!" << endl;
    result_file.close();
    
    cout << endl << "========================================" << endl;
    cout << "Experiment complete! Results saved to adjacent_heavy_denoise_results.txt" << endl;
    cout << "========================================" << endl;
    
    return 0;
}
