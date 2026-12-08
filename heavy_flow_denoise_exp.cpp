// 专门关注大流的去噪实验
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
    int num_packets = 5000000;
    vector<double> thetas = {2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0, 5.5, 6.0, 7.0, 8.0};
    
    cout << "========================================" << endl;
    cout << "Pure Heavy Flow Denoise Experiment" << endl;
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
    
    // 找到所有的大流（按不同比例划分）
    vector<pair<string, int>> flow_counts(ground_truth.begin(), ground_truth.end());
    sort(flow_counts.begin(), flow_counts.end(),
        [](const pair<string, int>& a, const pair<string, int>& b) {
            return a.second > b.second;
        });
    
    // 定义不同比例的Heavy Flow
    vector<pair<string, int>> top10_flows(flow_counts.begin(), flow_counts.begin() + 10);
    vector<pair<string, int>> top50_flows(flow_counts.begin(), flow_counts.begin() + 50);
    vector<pair<string, int>> top100_flows(flow_counts.begin(), flow_counts.begin() + 100);
    
    cout << endl << "Top 10 heavy flows:" << endl;
    for (int i = 0; i < 10; i++) {
        cout << "  Flow " << (i+1) << ": count = " << flow_counts[i].second << endl;
    }
    cout << endl;
    
    // 输出结果文件
    ofstream result_file("heavy_flow_denoise_results.txt");
    result_file << "Pure Heavy Flow Denoise Experiment Results" << endl;
    result_file << "=============================================" << endl << endl;
    result_file << "Experimental Parameters:" << endl;
    result_file << "  Memory: " << mem_kb << " KB, Arrays: " << arr << endl;
    result_file << "  Number of Packets: " << num_packets << endl << endl;
    
    // 1. 原始Borrow（没有去噪） - 计算不同Top-N的ARE
    cout << "Running original Borrow (without denoise)..." << endl;
    CMSketch* sketch_orig = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
    
    for (int i = 0; i < package_num; i++) {
        sketch_orig->borrow_insert(insert[i], 1);
    }
    
    double orig_top10_are = 0;
    double orig_top50_are = 0;
    double orig_top100_are = 0;
    
    for (int i = 0; i < 100; i++) {
        int real = flow_counts[i].second;
        int est = sketch_orig->borrow_query(flow_counts[i].first.c_str());
        double are = calculate_are(real, est);
        
        if (i < 10) orig_top10_are += are;
        if (i < 50) orig_top50_are += are;
        orig_top100_are += are;
    }
    
    orig_top10_are /= 10;
    orig_top50_are /= 50;
    orig_top100_are /= 100;
    
    cout << "Original Borrow Results:" << endl;
    cout << "  Top-10 ARE: " << fixed << setprecision(4) << orig_top10_are << endl;
    cout << "  Top-50 ARE: " << orig_top50_are << endl;
    cout << "  Top-100 ARE: " << orig_top100_are << endl;
    delete sketch_orig;
    
    // 记录原始结果
    result_file << "Original Borrow Results:" << endl;
    result_file << "  Top-10 ARE: " << orig_top10_are << endl;
    result_file << "  Top-50 ARE: " << orig_top50_are << endl;
    result_file << "  Top-100 ARE: " << orig_top100_are << endl << endl;
    result_file << "Borrow with Denoise Results (Heavy Flow Only):" << endl;
    
    // 打印表头
    cout << endl << "Running Borrow with denoise..." << endl;
    cout << setw(8) << "Theta" << setw(15) << "Top-10 ARE" << setw(15) << "Improv (%)" 
         << setw(15) << "Top-50 ARE" << setw(15) << "Improv (%)" 
         << setw(15) << "Top-100 ARE" << setw(15) << "Improv (%)" << endl;
    cout << "----------------------------------------------------------------------------------------------------" << endl;
    
    double best_theta = 0;
    double best_improvement = -100;
    
    // 2. 带去噪的Borrow - 测试不同的theta
    for (double theta : thetas) {
        CMSketch* sketch_denoise = new CMSketch(mem_kb * 1024 * 8 / COUNTER_SIZE / arr, arr);
        
        for (int i = 0; i < package_num; i++) {
            sketch_denoise->borrow_insert(insert[i], 1);
        }
        
        double top10_are = 0;
        double top50_are = 0;
        double top100_are = 0;
        
        for (int i = 0; i < 100; i++) {
            int real = flow_counts[i].second;
            int est = sketch_denoise->borrow_query_with_noise(flow_counts[i].first.c_str(), theta);
            double are = calculate_are(real, est);
            
            if (i < 10) top10_are += are;
            if (i < 50) top50_are += are;
            top100_are += are;
        }
        
        top10_are /= 10;
        top50_are /= 50;
        top100_are /= 100;
        
        double imp10 = (orig_top10_are - top10_are) / orig_top10_are * 100;
        double imp50 = (orig_top50_are - top50_are) / orig_top50_are * 100;
        double imp100 = (orig_top100_are - top100_are) / orig_top100_are * 100;
        
        // 跟踪最佳（基于Top-10）
        if (imp10 > best_improvement) {
            best_improvement = imp10;
            best_theta = theta;
        }
        
        cout << fixed << setprecision(1) << setw(8) << theta 
             << fixed << setprecision(4) 
             << setw(15) << top10_are << setw(14) << imp10 << "%" 
             << setw(15) << top50_are << setw(14) << imp50 << "%" 
             << setw(15) << top100_are << setw(14) << imp100 << "%" << endl;
        
        result_file << "  Theta = " << theta << ":" << endl;
        result_file << "    Top-10 ARE: " << top10_are << " (Improvement: " << imp10 << "%)" << endl;
        result_file << "    Top-50 ARE: " << top50_are << " (Improvement: " << imp50 << "%)" << endl;
        result_file << "    Top-100 ARE: " << top100_are << " (Improvement: " << imp100 << "%)" << endl;
        
        delete sketch_denoise;
    }
    
    // 总结
    cout << endl << "========================================" << endl;
    cout << "Best Theta: " << fixed << setprecision(1) << best_theta 
         << " with Top-10 Improvement: " << fixed << setprecision(2) << best_improvement << "%" << endl;
    cout << "========================================" << endl;
    
    result_file << endl << "Experiment Summary:" << endl;
    result_file << "  Best Theta (Top-10): " << best_theta << endl;
    result_file << "  Maximum Top-10 Improvement: " << fixed << setprecision(2) << best_improvement << "%" << endl;
    result_file << endl << "Experiment complete!" << endl;
    result_file.close();
    
    cout << endl << "Results saved to heavy_flow_denoise_results.txt" << endl;
    
    return 0;
}
