#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <iomanip>
#include <unordered_map>
#include "cmsketch.h"
#include "params.h"

using namespace std;

static vector<string> load_packets(const char* filename, int number) {
    vector<string> packets;
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) {
        cerr << "CRITICAL ERROR: could not open " << filename << endl;
        return packets;
    }
    char buf[15];
    int package_num = 0;
    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        packets.emplace_back(buf, 13);
        package_num++;
    }
    fclose(file_stream);
    return packets;
}

int main() {
    int number = 3000000;
    double mem = 200.0;
    int arr = 4;
    int repeat = LOOP_NUM;

    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    vector<string> packets = load_packets(filename, number);
    if (packets.empty()) return -1;
    cout << "Loaded " << packets.size() << " packets." << endl;

    int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);

    auto measure = [&](const string& label, bool use_simd) {
        double total_time = 0;
        for (int r = 0; r < repeat; r++) {
            CMSketch sk(w, arr);
            auto start = chrono::system_clock::now();
            for (auto const& pkt : packets) {
                if (use_simd) sk.borrow_insert_simd(pkt.c_str(), 1);
                else sk.borrow_insert(pkt.c_str(), 1);
            }
            auto end = chrono::system_clock::now();
            total_time += chrono::duration<double>(end - start).count();
        }
        double throughput = ((double)packets.size() * repeat) / (total_time * 1000000.0);
        cout << label << ": " << fixed << setprecision(3) << throughput << " Mpps" << endl;
        return throughput;
    };

    // Plain CM baseline (no borrowing at all) for reference.
    double cm_throughput;
    {
        double total_time = 0;
        for (int r = 0; r < repeat; r++) {
            CMSketch sk(w, arr);
            auto start = chrono::system_clock::now();
            for (auto const& pkt : packets) {
                sk.Insert(pkt.c_str(), 1);
            }
            auto end = chrono::system_clock::now();
            total_time += chrono::duration<double>(end - start).count();
        }
        cm_throughput = ((double)packets.size() * repeat) / (total_time * 1000000.0);
        cout << "Plain CM: " << fixed << setprecision(3) << cm_throughput << " Mpps" << endl;
    }

    double borrow_throughput = measure("BORROW (scalar)", false);
    double simd_throughput = measure("BORROW (SIMD-style)", true);

    ofstream outfile("throughput_simd_results.txt");
    outfile << "Algorithm\tThroughput(Mpps)" << endl;
    outfile << "Plain_CM\t" << fixed << setprecision(3) << cm_throughput << endl;
    outfile << "BORROW_scalar\t" << borrow_throughput << endl;
    outfile << "BORROW_simd\t" << simd_throughput << endl;
    outfile << endl;
    outfile << "Improvement (simd vs scalar): " << setprecision(2)
            << (simd_throughput / borrow_throughput - 1.0) * 100.0 << "%" << endl;
    outfile << "Gap to plain CM closed: scalar=" << (borrow_throughput / cm_throughput * 100.0)
            << "%  simd=" << (simd_throughput / cm_throughput * 100.0) << "%" << endl;
    outfile.close();

    cout << "\nResults saved to throughput_simd_results.txt" << endl;
    return 0;
}
