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
    int arr = 4;
    int repeat = 7;            // best-of-repeat to suppress background noise
    double mem_sizes[] = {200.0, 400.0, 600.0, 800.0, 1000.0};
    int n_mem = sizeof(mem_sizes) / sizeof(mem_sizes[0]);

    const char* filename = "d:\\CAIDA19.dat";
    vector<string> packets = load_packets(filename, number);
    if (packets.empty()) return -1;
    cout << "Loaded " << packets.size() << " packets.\n" << endl;

    // ---- Correctness gate (mirrors verify_simd_correctness.cpp scale) ----
    // big_adding() has a probabilistic branch; on some datasets it fires even
    // at 200K/200KB, making scalar and simd_fast consume rand() differently and
    // diverge for a handful of flows (an RNG artefact, not a logic bug). We run
    // the gate under borrow_det_mode so that branch is fixed and the two paths
    // are compared apples-to-apples: mismatches=0 then proves identical
    // counter/query behaviour.
    {
        borrow_det_mode = 1;
        int vn = 200000;
        double mem = 200.0;
        int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);
        CMSketch sk_scalar(w, arr), sk_fast(w, arr);
        unordered_map<string,int> gt;
        for (int i = 0; i < vn && i < (int)packets.size(); i++) {
            sk_scalar.borrow_insert(packets[i].c_str(), 1);
            sk_fast.borrow_insert_simd_fast(packets[i].c_str(), 1);
            gt[packets[i]]++;
        }
        long long mism = 0;
        for (auto const& kv : gt)
            if (sk_scalar.borrow_query(kv.first.c_str()) != sk_fast.borrow_query(kv.first.c_str()))
                mism++;
        cout << "Correctness gate (" << vn << " pkts, 200KB, det-mode): "
             << gt.size() << " flows checked, mismatches=" << mism
             << (mism == 0 ? "  [PASS: simd_fast == scalar]" : "  [FAIL]") << "\n" << endl;
        borrow_det_mode = 0;
    }

    auto measure = [&](double mem, int mode) {  // 0=scalar(both) 1=simd 2=simd_fast 3=notech 4=idle
        int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);
        double best_time = 1e18;
        for (int r = 0; r < repeat; r++) {
            CMSketch sk(w, arr);
            auto start = chrono::system_clock::now();
            for (auto const& pkt : packets) {
                if (mode == 0)      sk.borrow_insert(pkt.c_str(), 1);
                else if (mode == 1) sk.borrow_insert_simd(pkt.c_str(), 1);
                else if (mode == 2) sk.borrow_insert_simd_fast(pkt.c_str(), 1);
                else if (mode == 3) sk.borrow_insert_notech(pkt.c_str(), 1);
                else                sk.borrow_insert_idle(pkt.c_str(), 1);
            }
            auto end = chrono::system_clock::now();
            double t = chrono::duration<double>(end - start).count();
            if (t < best_time) best_time = t;   // best-of: least background interference
        }
        return ((double)packets.size()) / (best_time * 1000000.0);
    };

    vector<double> scalar_tp(n_mem), simd_tp(n_mem), fast_tp(n_mem),
                   notech_tp(n_mem), idle_tp(n_mem);

    cout << left << setw(9) << "Mem(KB)"
         << setw(13) << "Notech"
         << setw(13) << "Idle"
         << setw(13) << "Both"
         << setw(13) << "SIMD"
         << setw(13) << "SIMD-fast"
         << setw(15) << "fast/scalar"
         << "fast/simd" << endl;
    cout << string(94, '-') << endl;

    for (int i = 0; i < n_mem; i++) {
        double mem = mem_sizes[i];
        notech_tp[i] = measure(mem, 3);
        idle_tp[i]   = measure(mem, 4);
        scalar_tp[i] = measure(mem, 0);
        simd_tp[i]   = measure(mem, 1);
        fast_tp[i]   = measure(mem, 2);
        double up_sc = (fast_tp[i] / scalar_tp[i] - 1.0) * 100.0;
        double up_si = (fast_tp[i] / simd_tp[i] - 1.0) * 100.0;
        cout << left << setw(9) << (int)mem << fixed << setprecision(3)
             << setw(13) << notech_tp[i]
             << setw(13) << idle_tp[i]
             << setw(13) << scalar_tp[i]
             << setw(13) << simd_tp[i]
             << setw(13) << fast_tp[i]
             << setprecision(2)
             << setw(15) << (to_string(up_sc) + "%")
             << up_si << "%" << endl;
    }

    ofstream outfile("throughput_simd_mem_results_caida19.txt");
    outfile << "# Borrow insert throughput on CM framework: full non-SIMD ladder vs SIMD vs SIMD-fast\n";
    outfile << "# Dataset: CAIDA19.dat, packets=" << packets.size()
            << ", arr=" << arr << ", best-of-" << repeat << " runs, unit=Mpps\n";
    outfile << "# notech   = borrow_insert_notech (own counter only, saturate on overflow)\n";
    outfile << "# idle     = borrow_insert_idle (+ single-level idle-bits borrowing)\n";
    outfile << "# both     = borrow_insert (idle-bits + deep again_borrow, pre-SIMD baseline)\n";
    outfile << "# SIMD     = borrow_insert_simd (table-lookup fast path)\n";
    outfile << "# SIMD-fast= borrow_insert_simd_fast (drops research bookkeeping + branchless wrap)\n";
    outfile << "Mem(KB)\tNotech\tIdle\tBoth\tSIMD\tSIMD_fast\tfast_vs_both(%)\tfast_vs_simd(%)\n";
    for (int i = 0; i < n_mem; i++) {
        double up_sc = (fast_tp[i] / scalar_tp[i] - 1.0) * 100.0;
        double up_si = (fast_tp[i] / simd_tp[i] - 1.0) * 100.0;
        outfile << (int)mem_sizes[i] << "\t"
                << fixed << setprecision(3)
                << notech_tp[i] << "\t" << idle_tp[i] << "\t" << scalar_tp[i] << "\t"
                << simd_tp[i] << "\t" << fast_tp[i] << "\t"
                << setprecision(2) << up_sc << "\t" << up_si << "\n";
    }
    outfile.close();

    cout << "\nResults saved to throughput_simd_mem_results_caida19.txt" << endl;
    return 0;
}
