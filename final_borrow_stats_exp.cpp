// 最终的 Borrow 标志位统计实验
#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>
#include "params.h"
#include "sketch.h"
#include "cmsketch.h"

using namespace std;

char insert[3000000 + 3000000 / 5][15];

int main() {
    cout << "================================================" << endl;
    cout << "Final Borrow Flags & High Only Stats Experiment" << endl;
    cout << "3 million packets, memory 200/400/600/800/1000 KB" << endl;
    cout << "================================================" << endl << endl;

    int number = 3000000;
    int arr = 4;
    vector<double> mem_list = {200.0, 400.0, 600.0, 800.0, 1000.0};
    
    // 先读数据
    const char* filename_data = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    FILE *file_stream = fopen(filename_data, "rb");
    if (!file_stream) { 
        cerr << "ERROR: Could not open data file: " << filename_data << endl; 
        return 1; 
    }

    int package_num = 0;
    while (fread(insert[package_num], 13, 1, file_stream) && package_num < number) {
        package_num++;
    }
    fclose(file_stream);
    cout << "Data loaded: " << package_num << " packets" << endl << endl;
    
    // 输出文件
    ofstream outfile("final_borrow_stats_results.txt");
    outfile << "Final Borrow Flags & High Only Statistics" << endl;
    outfile << "=================================================" << endl << endl;
    outfile << "Memory(KB)\t00(%)\t\t01(%)\t\t11(%)\t\t10(%)\t\tHighOnly(%)" << endl;
    outfile << "-----------------------------------------------------------------------------------------" << endl;
    
    cout << "Memory(KB)\t00(%)\t\t01(%)\t\t11(%)\t\t10(%)\t\tHighOnly(%)" << endl;
    cout << "-----------------------------------------------------------------------------------------" << endl;
    
    // 跑每个内存
    for (double mem : mem_list) {
        int w = mem * 1024 * 8 / COUNTER_SIZE / arr;
        CMSketch* sketch = new CMSketch(w, arr);
        
        // 插入数据
        for (int i = 0; i < package_num; i++) {
            sketch->borrow_insert(insert[i], 1);
        }
        
        // 获取标志位百分比
        double p00, p01, p11, p10;
        sketch->get_flag_percentages(p00, p01, p11, p10);
        
        // 获取 High Only 百分比
        long long high_only_count = sketch->get_high_only_count();
        double high_only_percent = (double)high_only_count / package_num * 100.0;
        
        // 输出控制台
        cout << fixed << setprecision(4);
        cout << (int)mem << "KB\t\t"
             << p00 << "%\t\t"
             << p01 << "%\t\t"
             << p11 << "%\t\t"
             << p10 << "%\t\t"
             << high_only_percent << "%" << endl;
        
        // 输出文件
        outfile << fixed << setprecision(4);
        outfile << (int)mem << "KB\t\t"
                << p00 << "%\t\t"
                << p01 << "%\t\t"
                << p11 << "%\t\t"
                << p10 << "%\t\t"
                << high_only_percent << "%" << endl;
        
        delete sketch;
    }
    
    outfile << endl << "Complete!" << endl;
    outfile.close();
    
    cout << endl << "Results saved to final_borrow_stats_results.txt" << endl;
    return 0;
}
