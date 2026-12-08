#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include "cmsketch.h"
#include "params.h"

using namespace std;

struct AccResult {
    double are, precision, recall, f1;
};

AccResult measure_accuracy(int w, int arr, vector<string>& packets,
                           unordered_map<string,int>& ground_truth,
                           bool use_simd, double theta, double heavy_threshold) {
    CMSketch sk(w, arr);
    for (auto const& pkt : packets) {
        if (use_simd) sk.borrow_insert_simd(pkt.c_str(), 1);
        else          sk.borrow_insert(pkt.c_str(), 1);
    }

    vector<pair<string,int>> flows(ground_truth.begin(), ground_truth.end());
    sort(flows.begin(), flows.end(), [](auto& a, auto& b){ return a.second < b.second; });

    int flow_num = (int)flows.size();
    int ele_flow_num = 0, tp = 0, reported_p = 0, reported_tp = 0;
    double ele_error = 0;
    int c = 0;

    for (auto const& [flow_key, real_val] : flows) {
        int est_val = sk.borrow_query_with_noise(flow_key.c_str(), theta);
        double diff = abs(est_val - real_val);

        if (real_val >= heavy_threshold) tp++;
        if (est_val >= heavy_threshold) {
            reported_p++;
            if (real_val >= heavy_threshold) reported_tp++;
        }
        if (c++ >= (int)(0.99 * flow_num)) {
            if ((double)real_val >= heavy_threshold) {
                ele_flow_num++;
                ele_error += diff / (double)real_val;
            }
        }
    }

    AccResult r;
    r.are = ele_flow_num > 0 ? ele_error / ele_flow_num : 0;
    r.precision = reported_p > 0 ? (double)reported_tp / reported_p : 0;
    r.recall = tp > 0 ? (double)reported_tp / tp : 0;
    r.f1 = (r.precision + r.recall > 0) ? 2 * r.precision * r.recall / (r.precision + r.recall) : 0;
    return r;
}

int main() {
    int number = 3000000;
    double mem = 200.0;
    int arr = 4;
    double theta = 5.0;
    double heavy_threshold = 200.0;
    int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);

    const char* filename = "d:/Borrow/pyramid_denoise/caida18.dat";
    FILE *file_stream = fopen(filename, "rb");
    if (!file_stream) { cerr << "cannot open data file" << endl; return -1; }

    vector<string> packets;
    unordered_map<string, int> ground_truth;
    char buf[15];
    int package_num = 0;
    while (fread(buf, 13, 1, file_stream) && package_num < number) {
        packets.emplace_back(buf, 13);
        ground_truth[string(buf, 13)]++;
        package_num++;
    }
    fclose(file_stream);
    cout << "Loaded " << packets.size() << " packets, " << ground_truth.size() << " flows." << endl;

    int repeat = 5;
    double s_are=0, s_p=0, s_r=0, s_f1=0;
    double m_are=0, m_p=0, m_r=0, m_f1=0;

    for (int i = 0; i < repeat; i++) {
        auto rs = measure_accuracy(w, arr, packets, ground_truth, false, theta, heavy_threshold);
        s_are += rs.are; s_p += rs.precision; s_r += rs.recall; s_f1 += rs.f1;

        auto rm = measure_accuracy(w, arr, packets, ground_truth, true, theta, heavy_threshold);
        m_are += rm.are; m_p += rm.precision; m_r += rm.recall; m_f1 += rm.f1;

        cout << "Round " << i << ": scalar ARE=" << rs.are << " simd ARE=" << rm.are << endl;
    }

    s_are /= repeat; s_p /= repeat; s_r /= repeat; s_f1 /= repeat;
    m_are /= repeat; m_p /= repeat; m_r /= repeat; m_f1 /= repeat;

    cout << "\n=== BORROW Accuracy Comparison (theta=" << theta << ", mem=" << mem << "KB) ===" << endl;
    cout << "Scalar: ARE=" << s_are << " P=" << s_p << " R=" << s_r << " F1=" << s_f1 << endl;
    cout << "SIMD:   ARE=" << m_are << " P=" << m_p << " R=" << m_r << " F1=" << m_f1 << endl;
    return 0;
}
