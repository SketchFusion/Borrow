// throughput_cu_c_exp.cpp
// -----------------------------------------------------------------------------
// Insert + Query throughput (Mpps) for the 10-bar comparison, replicated on the
// CU (Conservative Update) and C (signed Count) sketch families, mirroring the
// CM-sketch Fig.20 comparison.
//
// Bars per family:
//    1. Plain              (CU::Insert / CSketch::Insert)
//    2. Pyramid            (PCUSketch / PCSketch, Word-Acceleration first level)
//    3. SEAD-S             (static SEAD counter)
//    4. SEAD-D             (dynamic SEAD counter)
//    5. Borrow (no tech)   (own counter only, saturate on overflow)
//    6. Borrow (idle)      (+ single-level Idle-bits Borrowing)
//    7. Borrow (both)      (full borrow_insert: idle-bits + deep again_borrow)
//    8. Borrow (notech-simd) (batched-prefetch SIMD of bar 5, bit-identical)
//    9. Borrow (idle-simd)   (batched-prefetch SIMD of bar 6, bit-identical)
//   10. Borrow (both-simd)   (SIMD of bar 7, borrow_insert_simd)
//
// Bars 8-10 are the SIMD counterparts of the three scalar borrow bars (5-7);
// each produces byte-identical counters to its scalar version (verified via
// verify_notech_idle_simd.cpp), so borrow_query results are unchanged and only
// insert throughput differs.
//
// Sizing matches the existing experiments: array counters sized to `mem` KB at
// COUNTER_SIZE bits each over `arr` rows; Pyramid sized by 64-bit words.
// Throughput = (#packets * LOOP_NUM) / total_seconds / 1e6.
// This is the CAIDA19 dataset variant of throughput_cu_c_exp.cpp.
// -----------------------------------------------------------------------------
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <iomanip>
#include <unordered_map>
#include "params.h"
#include "cmsketch.h"
#include "pcmsketch.h"
#include "cusketch.h"
#include "csketch.h"
#include "PCUSketch.h"
#include "PCSketch.h"

using namespace std;

static vector<string> load_packets(const char* filename, int number) {
    vector<string> packets;
    FILE *f = fopen(filename, "rb");
    if (!f) { cerr << "CRITICAL ERROR: could not open " << filename << endl; return packets; }
    char buf[15];
    int n = 0;
    while (fread(buf, 13, 1, f) && n < number) { packets.emplace_back(buf, 13); n++; }
    fclose(f);
    return packets;
}

struct Row { string family, algo; double ins_mpps, qry_mpps; };

int main() {
    const int number  = 3000000;
    const double mem   = 200.0;     // KB
    const int arr      = 4;
    const int repeat   = LOOP_NUM;
    const int word_size = 64;

    const char* filename = "d:\\CAIDA19.dat";
    vector<string> packets = load_packets(filename, number);
    if (packets.empty()) return -1;
    cout << "Loaded " << packets.size() << " packets." << endl;

    // distinct keys for the query phase
    unordered_map<string,int> uniq;
    for (auto const& p : packets) uniq[p]++;
    vector<string> keys; keys.reserve(uniq.size());
    for (auto const& kv : uniq) keys.push_back(kv.first);
    cout << "Distinct keys: " << keys.size() << endl;

    const int w   = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);  // array width per row
    const int w_p = (int)(mem * 1024 * 8 / (word_size * 2));     // Pyramid word count

    vector<Row> results;

    // Generic timer: builds a fresh sketch each repeat, times insert over all
    // packets and query over all distinct keys. INS/QRY are lambdas.
    auto bench = [&](const string& family, const string& algo,
                     auto make, auto ins, auto qry) {
        double t_ins = 0, t_qry = 0;
        volatile long long sink = 0;
        for (int r = 0; r < repeat; r++) {
            auto* sk = make();
            auto s0 = chrono::system_clock::now();
            for (auto const& p : packets) ins(sk, p.c_str());
            auto s1 = chrono::system_clock::now();
            for (auto const& k : keys) sink += qry(sk, k.c_str());
            auto s2 = chrono::system_clock::now();
            t_ins += chrono::duration<double>(s1 - s0).count();
            t_qry += chrono::duration<double>(s2 - s1).count();
            delete sk;
        }
        (void)sink;
        double ins_mpps = ((double)packets.size() * repeat) / (t_ins * 1e6);
        double qry_mpps = ((double)keys.size()    * repeat) / (t_qry * 1e6);
        results.push_back({family, algo, ins_mpps, qry_mpps});
        cout << left << setw(4) << family << " " << setw(18) << algo
             << "  insert " << fixed << setprecision(3) << setw(8) << ins_mpps
             << " Mpps   query " << setw(8) << qry_mpps << " Mpps" << endl;
    };

    // ---------------- CM family (validation vs published Fig.20) ----------------
    cout << "\n==== CM family (validation) ====" << endl;
    bench("CM", "Plain",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->Insert(k, 1); },
          [](CMSketch* s, const char* k){ return s->Query(k); });
    bench("CM", "Pyramid",
          [&]{ return new PCMSketch(w_p, arr, word_size); },
          [](PCMSketch* s, const char* k){ s->Insert1(k); },
          [](PCMSketch* s, const char* k){ return s->Query1(k); });
    bench("CM", "SEAD-S",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->sead_insert(k, 1); },
          [](CMSketch* s, const char* k){ return s->sead_query(k); });
    bench("CM", "SEAD-D",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->seadd_insert(k, 1); },
          [](CMSketch* s, const char* k){ return s->seadd_query(k); });
    bench("CM", "Borrow-notech",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CM", "Borrow-idle",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CM", "Borrow-both",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CM", "Borrow-notech-simd",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert_notech_simd(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CM", "Borrow-idle-simd",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert_idle_simd(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CM", "Borrow-both-simd",
          [&]{ return new CMSketch(w, arr); },
          [](CMSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
          [](CMSketch* s, const char* k){ return s->borrow_query(k); });

    // ---------------- CU family ----------------
    cout << "\n==== CU family ====" << endl;
    bench("CU", "Plain",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->Insert(k, 1); },
          [](CUSketch* s, const char* k){ return s->Query(k); });
    bench("CU", "Pyramid",
          [&]{ return new PCUSketch(w_p, arr, word_size); },
          [](PCUSketch* s, const char* k){ s->Insert(k); },
          [](PCUSketch* s, const char* k){ return s->Query(k); });
    bench("CU", "SEAD-S",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->sead_insert(k, 1); },
          [](CUSketch* s, const char* k){ return s->sead_query(k); });
    bench("CU", "SEAD-D",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->seadd_insert(k, 1); },
          [](CUSketch* s, const char* k){ return s->seadd_query(k); });
    bench("CU", "Borrow-notech",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CU", "Borrow-idle",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CU", "Borrow-both",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CU", "Borrow-notech-simd",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert_notech_simd(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CU", "Borrow-idle-simd",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert_idle_simd(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });
    bench("CU", "Borrow-both-simd",
          [&]{ return new CUSketch(w, arr); },
          [](CUSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
          [](CUSketch* s, const char* k){ return s->borrow_query(k); });

    // ---------------- C family ----------------
    cout << "\n==== C (signed) family ====" << endl;
    bench("C", "Plain",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->Insert(k, 1); },
          [](CSketch* s, const char* k){ return s->Query(k); });
    bench("C", "Pyramid",
          [&]{ return new PCSketch(w_p, arr, word_size); },
          [](PCSketch* s, const char* k){ s->Insert(k); },
          [](PCSketch* s, const char* k){ return s->Query(k); });
    bench("C", "SEAD-S",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->sead_insert(k, 1); },
          [](CSketch* s, const char* k){ return s->sead_query(k); });
    bench("C", "SEAD-D",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->seadd_insert(k, 1); },
          [](CSketch* s, const char* k){ return s->seadd_query(k); });
    bench("C", "Borrow-notech",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });
    bench("C", "Borrow-idle",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });
    bench("C", "Borrow-both",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });
    bench("C", "Borrow-notech-simd",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert_notech_simd(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });
    bench("C", "Borrow-idle-simd",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert_idle_simd(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });
    bench("C", "Borrow-both-simd",
          [&]{ return new CSketch(w, arr); },
          [](CSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
          [](CSketch* s, const char* k){ return s->borrow_query(k); });

    // ---------------- write results ----------------
    ofstream out("throughput_cu_c_results_caida19.txt");
    out << "Family\tAlgorithm\tInsert(Mpps)\tQuery(Mpps)" << endl;
    for (auto const& r : results)
        out << r.family << "\t" << r.algo << "\t"
            << fixed << setprecision(3) << r.ins_mpps << "\t" << r.qry_mpps << endl;
    out.close();

    cout << "\nResults saved to throughput_cu_c_results_caida19.txt" << endl;
    return 0;
}
