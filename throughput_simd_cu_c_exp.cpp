// throughput_simd_cu_c_exp.cpp
// -----------------------------------------------------------------------------
// SIMD-vs-scalar throughput (insert, Mpps) for the Borrow insert path,
// replicated across the CM, CU and C sketch families. This extends the CM-only
// throughput_simd_exp.cpp to CU and C, which now have their own
// borrow_insert_simd() variants.
//
// For each family we time the full non-SIMD Borrow ladder next to the SIMD
// "both techniques" path:
//   * Plain            (reference upper bound, no borrowing)
//   * Borrow (notech)  borrow_insert_notech()  own counter only, saturate
//   * Borrow (idle)    borrow_insert_idle()    + single-level idle-bits borrow
//   * Borrow (both)    borrow_insert()         idle-bits + deep again_borrow (scalar)
//   * Borrow (SIMD)    borrow_insert_simd()    SIMD control-flow of "both"
// and report the SIMD speed-up over scalar "both" plus the gap-to-plain closed.
//
// Correctness: after one identical insert pass, the scalar "both" and SIMD
// counter arrays must have the same checksum (the SIMD path is a control-flow
// optimization, not an arithmetic change). We assert this before timing.
//
// Sizing mirrors throughput_cu_c_exp.cpp: mem=200KB, arr=4, COUNTER_SIZE bits.
// Throughput = (#packets * LOOP_NUM) / insert_seconds / 1e6.
// -----------------------------------------------------------------------------
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <iomanip>
#include <sstream>
#include "params.h"
#include "cmsketch.h"
#include "cusketch.h"
#include "csketch.h"

using namespace std;

static vector<string> load_packets(const char* filename, int number) {
    vector<string> packets;
    FILE* f = fopen(filename, "rb");
    if (!f) { cerr << "CRITICAL ERROR: could not open " << filename << endl; return packets; }
    char buf[15];
    int n = 0;
    while (fread(buf, 13, 1, f) && n < number) { packets.emplace_back(buf, 13); n++; }
    fclose(f);
    return packets;
}

struct Row {
    string family;
    double plain, notech, idle, scalar, simd;   // insert Mpps
    bool match;                                  // scalar/SIMD counter checksums agree
};

int main() {
    const int number = 3000000;
    const double mem = 200.0;        // KB
    const int arr    = 4;
    const int repeat = LOOP_NUM;

    const char* filename = "d:\\Borrow\\pyramid_denoise\\caida18.dat";
    vector<string> packets = load_packets(filename, number);
    if (packets.empty()) return -1;
    cout << "Loaded " << packets.size() << " packets." << endl;

    const int w = (int)(mem * 1024 * 8 / COUNTER_SIZE / arr);

    // Generic per-family driver. make() builds a fresh sketch; the insert
    // lambdas run each variant. chk() returns the counter checksum for the
    // scalar-vs-SIMD correctness assertion.
    auto run_family = [&](const string& family,
                          auto make, auto ins_plain, auto ins_notech,
                          auto ins_idle, auto ins_scalar, auto ins_simd,
                          auto chk) -> Row {
        // ---- correctness: one identical pass, compare checksums ----
        // Enable deterministic mode so big_adding()'s probabilistic branch is
        // fixed; otherwise scalar and SIMD consume rand() differently and the
        // counters legitimately diverge even though the logic is identical.
        unsigned long long cs_scalar, cs_simd;
        {
            borrow_det_mode = 1;
            auto* a = make();
            for (auto const& p : packets) ins_scalar(a, p.c_str());
            cs_scalar = chk(a);
            delete a;
            auto* b = make();
            for (auto const& p : packets) ins_simd(b, p.c_str());
            cs_simd = chk(b);
            delete b;
            borrow_det_mode = 0;
        }
        bool match = (cs_scalar == cs_simd);

        // ---- timing ----
        auto time_it = [&](auto ins) {
            double t = 0;
            for (int r = 0; r < repeat; r++) {
                auto* sk = make();
                auto s0 = chrono::system_clock::now();
                for (auto const& p : packets) ins(sk, p.c_str());
                auto s1 = chrono::system_clock::now();
                t += chrono::duration<double>(s1 - s0).count();
                delete sk;
            }
            return ((double)packets.size() * repeat) / (t * 1e6);
        };

        Row row;
        row.family = family;
        row.plain  = time_it(ins_plain);
        row.notech = time_it(ins_notech);
        row.idle   = time_it(ins_idle);
        row.scalar = time_it(ins_scalar);
        row.simd   = time_it(ins_simd);
        row.match  = match;

        cout << left << setw(3) << family
             << "  plain "  << fixed << setprecision(3) << setw(8) << row.plain
             << "  notech " << setw(8) << row.notech
             << "  idle "   << setw(8) << row.idle
             << "  both "   << setw(8) << row.scalar
             << "  simd "   << setw(8) << row.simd
             << "  checksum " << (match ? "MATCH" : "MISMATCH!") << endl;
        return row;
    };

    vector<Row> results;

    cout << "\n==== CM family ====" << endl;
    results.push_back(run_family("CM",
        [&]{ return new CMSketch(w, arr); },
        [](CMSketch* s, const char* k){ s->Insert(k, 1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
        [](CMSketch* s, const char* k){ s->borrow_insert(k, 1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
        [](CMSketch* s){ return s->counter_checksum(); }));

    cout << "\n==== CU family ====" << endl;
    results.push_back(run_family("CU",
        [&]{ return new CUSketch(w, arr); },
        [](CUSketch* s, const char* k){ s->Insert(k, 1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
        [](CUSketch* s, const char* k){ s->borrow_insert(k, 1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
        [](CUSketch* s){ return s->counter_checksum(); }));

    cout << "\n==== C (signed) family ====" << endl;
    results.push_back(run_family("C",
        [&]{ return new CSketch(w, arr); },
        [](CSketch* s, const char* k){ s->Insert(k, 1); },
        [](CSketch* s, const char* k){ s->borrow_insert_notech(k, 1); },
        [](CSketch* s, const char* k){ s->borrow_insert_idle(k, 1); },
        [](CSketch* s, const char* k){ s->borrow_insert(k, 1); },
        [](CSketch* s, const char* k){ s->borrow_insert_simd(k, 1); },
        [](CSketch* s){ return s->counter_checksum(); }));

    // ---------------- write results ----------------
    ofstream out("throughput_simd_cu_c_results.txt");
    out << "SIMD-vs-scalar Borrow insert throughput (Mpps), full non-SIMD ladder + SIMD" << endl;
    out << "Build: g++ -O2, single thread. Data: caida18.dat first " << packets.size()
        << " packets, mem=" << mem << "KB, arr=" << arr
        << ", COUNTER_SIZE=" << COUNTER_SIZE << ", LOOP_NUM=" << repeat << "." << endl;
    out << endl;
    out << left << setw(4) << "Fam"
        << setw(12) << "Plain"
        << setw(15) << "Borrow-notech"
        << setw(13) << "Borrow-idle"
        << setw(13) << "Borrow-both"
        << setw(13) << "Borrow-simd"
        << setw(12) << "SIMD-gain"
        << setw(20) << "gap-closed"
        << "checksum" << endl;
    for (auto const& r : results) {
        double gain = (r.simd / r.scalar - 1.0) * 100.0;
        double scalar_gap = r.scalar / r.plain * 100.0;
        double simd_gap   = r.simd   / r.plain * 100.0;
        ostringstream gapcol, gaincol;
        gapcol  << fixed << setprecision(1) << scalar_gap << "%->" << simd_gap << "%";
        gaincol << fixed << setprecision(1) << gain << "%";
        out << left << setw(4) << r.family
            << fixed << setprecision(3)
            << setw(12) << r.plain
            << setw(15) << r.notech
            << setw(13) << r.idle
            << setw(13) << r.scalar
            << setw(13) << r.simd
            << setw(12) << gaincol.str()
            << setw(20) << gapcol.str()
            << (r.match ? "MATCH" : "MISMATCH") << endl;
    }
    out << endl;
    out << "Notes:" << endl;
    out << " * notech = borrow_insert_notech (own counter only, saturate on overflow)." << endl;
    out << " * idle   = borrow_insert_idle   (+ single-level idle-bits borrowing)." << endl;
    out << " * both   = borrow_insert        (idle-bits + deep again_borrow, scalar)." << endl;
    out << " * simd   = borrow_insert_simd   (SIMD control-flow of the \"both\" path)." << endl;
    out << " * SIMD gain  = borrow_insert_simd / borrow_insert - 1 (insert throughput)." << endl;
    out << " * gap closed = borrow throughput as % of plain insert (both -> simd)." << endl;
    out << " * checksum   = scalar \"both\" and SIMD counter arrays identical after one pass" << endl;
    out << "                (SIMD is a control-flow optimization, arithmetic unchanged)." << endl;
    out.close();

    cout << "\nResults saved to throughput_simd_cu_c_results.txt" << endl;
    return 0;
}
