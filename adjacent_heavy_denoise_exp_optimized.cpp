// 优化的相邻大流去噪实验 - 改进对Heavy Flow的处理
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
    int num_packets = 5000000; // 用500万条数据，更充分
    // 更精细的Theta测试
    vector<double> thetas = {2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0, 5.5, 6.0, 7.0, 8.0};
    
    cout << "========================================" << endl;
    cout << "Optimized Adjacent Heavy Flow Denoise Experiment" << endl;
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
    
    // 找到所有的大流（前20个最大的流）
    vector<pair<string, int>> flow_counts(ground_truth.begin(), ground_truth.end());
    sort(flow_counts.begin(), flow_counts.end(),
        [](const pair<string, int>& a, const pair<string, int>& b) {
            return a.second > b.second;
        });
    
    cout << endl << "Top 10 heavy flows:" << endl;
    for (int i = 0; i < 10 && i < flow_counts.size(); i++) {
        cout << "  Flow " << (i+1) << ": count = " << flow_counts[i].second << endl;
    }
    cout << endl;
    
    // 输出结果文件
    ofstream result_file("adjacent_heavy_denoise_optimized_results.txt");
    result_file << "Optimized Adjacent Heavy Flow Denoise Experiment Results" << endl;
    result_file << "======================================================" << endl << endl;
    result_file << "Experimental Parameters:" << endl;
    result_file << "  Memory: " << mem_kb << " KB, Arrays: " << arr << endl;
    result_file << "  Number of Packets: " << num_packets << endl << endl;
    
    // 1. 原始Borrow（没有去噪）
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
        
        // 计算前20个大流的ARE
        bool is_heavy = false;
        for (int i = 0; i < 20; i++) {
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
    
    cout << "Original Borrow - Total ARE: " << fixed << setprecision(4) << orig_total_are 
         << ", Top-20 Heavy ARE: " << orig_heavy_are << endl;
    delete sketch_orig;
    
    // 记录结果
    result_file << "Original Borrow Results:" << endl;
    result_file << "  Total ARE: " << fixed << setprecision(4) << orig_total_are << endl;
    result_file << "  Top-20 Heavy Flow ARE: " << orig_heavy_are << endl << endl;
    result_file << "Borrow with Denoise Results:" << endl;
    
    cout << endl << "Running Borrow with denoise for different theta..." << endl;
    cout << setw(8) << "Theta" << setw(15) << "Total ARE" << setw(15) << "Improv (%)" 
         << setw(18) << "Top-20 ARE" << setw(18) << "Improv (%)" << endl;
    cout << "--------------------------------------------------------------------" << endl;
    
    // 2. 带去噪的Borrow - 测试不同的theta
    double best_theta = 0;
    double best_heavy_improvement = -100;
    
    for (double theta : thetas) {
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
            for (int i = 0; i < 20; i++) {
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
        
        // 跟踪最佳Theta
        if (improvement_heavy > best_heavy_improvement) {
            best_heavy_improvement = improvement_heavy;
            best_theta = theta;
        }
        
        cout << fixed << setprecision(1) << setw(8) << theta 
             << fixed << setprecision(4) << setw(15) << denoise_total_are
             << fixed << setprecision(2) << setw(15) << improvement_total << "%" 
             << fixed << setprecision(4) << setw(18) << denoise_heavy_are 
             << fixed << setprecision(2) << setw(16) << improvement_heavy << "%" << endl;
        
        result_file << "  Theta = " << theta << ":" << endl;
        result_file << "    Total ARE: " << fixed << setprecision(4) << denoise_total_are 
                   << " (Improvement: " << fixed << setprecision(2) << improvement_total << "%)" << endl;
        result_file << "    Top-20 Heavy Flow ARE: " << denoise_heavy_are 
                   << " (Improvement: " << improvement_heavy << "%)" << endl;
        
        delete sketch_denoise;
    }
    
    // 总结
    cout << endl << "========================================" << endl;
    cout << "Best Theta: " << best_theta << " with Heavy Flow Improvement: " 
         << fixed << setprecision(2) << best_heavy_improvement << "%" << endl;
    cout << "========================================" << endl;
    
    result_file << endl << "Experiment Summary:" << endl;
    result_file << "  Best Theta: " << best_theta << endl;
    result_file << "  Maximum Heavy Flow Improvement: " << fixed << setprecision(2) 
               << best_heavy_improvement << "%" << endl;
    result_file << endl << "Experiment complete!" << endl;
    result_file.close();
    
    cout << endl << "Results saved to adjacent_heavy_denoise_optimized_results.txt" << endl;
    
    return 0;
}
