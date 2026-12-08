// cbf_fpr_exp.cpp
// -----------------------------------------------------------------------------
// False-positive-rate (membership) before/after denoise, across a memory
// sweep, at theta=5, for three methods: CBF, SSVS, Tailored.
//
// FPR definition:
//   Query a batch of keys that were NEVER inserted; FPR = fraction judged
//   "present" by the method.
//     * before denoise : present_plain()   -> present iff raw estimate != 0
//     * after  denoise : present_denoise()  -> present iff the estimate exceeds
//                        the theta*noise floor (theta=5); a key within
//                        theta*noise is judged noise -> absent. This is where
//                        denoising suppresses false positives.
//
// Tailored's Query() floors empties to 1, so it can never report absence; the
// experiment uses its raw_query()-based membership predicates (Query() itself
// is untouched, keeping the frequency experiments intact). Likewise CBF and
// SSVS expose present_plain/present_denoise separate from their frequency
// denoise queries.
//
// The never-inserted test set is generated as random 13-byte keys, rejecting
// any that actually occur in the inserted flow set (so every test key is a
// true negative). LOOP_NUM repeats, results averaged.
//
// Output: cbf_fpr_results.txt
//   Memory(KB)  Method  FPR_before  FPR_after
// -----------------------------------------------------------------------------
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <cstdio>
#include <cstring>
#include "params.h"
#include "CBF.h"
#include "SSVS.h"
#include "Tailored.h"

using namespace std;

// Deterministic xorshift RNG (Math.random is not used; we want reproducible
// test keys without depending on libc rand()).
struct Rng {
    unsigned long long s;
    Rng(unsigned long long seed) : s(seed ? seed : 0x9E3779B97F4A7C15ULL) {}
    unsigned long long next() {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s;
    }
};

// Build a set of `count_keys` test keys (13 bytes each) guaranteed NOT to be
// in `inserted`. These are the true negatives whose non-zero query rate is FPR.
static vector<string> make_negative_keys(const unordered_map<string,int>& inserted,
                                         int count_keys, unsigned long long seed) {
    vector<string> out;
    out.reserve(count_keys);
    unordered_set<string> seen;
    Rng rng(seed);
    while ((int)out.size() < count_keys) {
        char buf[13];
        for (int b = 0; b < 13; b += 8) {
            unsigned long long r = rng.next();
            for (int k = 0; k < 8 && b + k < 13; k++)
                buf[b + k] = (char)((r >> (k * 8)) & 0xFF);
        }
        string key(buf, 13);
        if (inserted.count(key)) continue;   // reject true positives
        if (seen.count(key)) continue;        // reject duplicates
        seen.insert(key);
        out.push_back(key);
    }
    return out;
}

// Load distinct inserted flows (with counts) from the first `number` packets.
static unordered_map<string,int> load_flows(const char* data_file, int number) {
    unordered_map<string,int> unmp;
    FILE* f = fopen(data_file, "rb");
    if (!f) { cerr << "CRITICAL ERROR: could not open " << data_file << endl; return unmp; }
    char key[13];
    int n = 0;
    while (fread(key, 1, 13, f) == 13 && n < number) {
        unmp[string(key, 13)]++;
        n++;
    }
    fclose(f);
    return unmp;
}

struct Row { double mem; string method; double fpr_before, fpr_after; };

struct Dataset { const char* path; const char* name; const char* outfile; };

int main() {
    const int number   = 250000;    // packets read (matches the original CBF
                                     // FPR experiment; keeps the filter below
                                     // saturation so FPR is meaningful)
    const int arr      = 4;          // rows for SSVS
    const int neg_keys = 200000;     // number of never-inserted test keys
    const double theta = 5.0;
    const int repeat   = LOOP_NUM;

    vector<double> mem_list = {100.0, 144.0, 188.0, 232.0, 276.0,
                               320.0, 364.0, 408.0, 452.0, 496.0};

    vector<Dataset> datasets = {
        { "d:\\Borrow\\pyramid_denoise\\caida18.dat", "CAIDA18", "cbf_fpr_results_caida18.txt" },
        { "d:\\CAIDA19.dat",                          "CAIDA19", "cbf_fpr_results_caida19.txt" },
    };

    for (auto const& ds : datasets) {
        cout << "\n################ Dataset: " << ds.name << " ################" << endl;
        cout << "Loading flows from " << ds.path << " ..." << endl;
        unordered_map<string,int> flows = load_flows(ds.path, number);
        if (flows.empty()) { cerr << "Skipping " << ds.name << " (load failed)." << endl; continue; }
        cout << "Distinct inserted flows: " << flows.size() << endl;

        // Negative test set: same generation across all methods / memories for a
        // fair, apples-to-apples FPR comparison (rejects any key present in this
        // dataset's flow set).
        vector<string> neg = make_negative_keys(flows, neg_keys, 0xABCDEF1234567ULL);
        cout << "Generated " << neg.size() << " never-inserted test keys." << endl;

        vector<Row> results;

        // For each method: FPR before (plain) and after (denoise) over the
        // negative set, averaged over `repeat` freshly-built sketches.
        auto run_method = [&](double mem, const string& method,
                              auto make, auto ins, auto present_before, auto present_after) {
            double sum_before = 0, sum_after = 0;
            for (int r = 0; r < repeat; r++) {
                auto* sk = make();
                for (auto const& kv : flows) ins(sk, kv.first.c_str(), kv.second);

                long long fp_before = 0, fp_after = 0;
                for (auto const& key : neg) {
                    if (present_before(sk, key.c_str())) fp_before++;
                    if (present_after(sk, key.c_str()))  fp_after++;
                }
                sum_before += (double)fp_before / neg.size();
                sum_after  += (double)fp_after  / neg.size();
                delete sk;
            }
            Row row{mem, method, sum_before / repeat, sum_after / repeat};
            results.push_back(row);
            cout << "  " << method << "  mem=" << mem << "KB"
                 << "  FPR_before=" << row.fpr_before
                 << "  FPR_after="  << row.fpr_after << endl;
        };

        for (double mem : mem_list) {
            cout << "\n==== " << ds.name << "  Memory = " << mem << " KB ====" << endl;

            // CBF: borrow-counter path. Sizing mirrors the user's original CBF
            // FPR experiment (m rows, per-row width = bytes/2/m).
            {
                const int m = 12;
                const int cbf_w = (int)(mem * 1024 / 2 / m);
                run_method(mem, "CBF",
                    [&]{ return new CBF(cbf_w, m); },
                    [](CBF* s, const char* k, int c){ s->borrow_insert(k, c); },
                    [](CBF* s, const char* k){ return s->present_plain(k); },
                    [&](CBF* s, const char* k){ return s->present_denoise(k, theta); });
            }

            // SSVS: mem bytes total, arr rows.
            run_method(mem, "SSVS",
                [&]{ return new SSVS((int)(mem * 1024), arr); },
                [](SSVS* s, const char* k, int c){ s->Insert(k, c); },
                [](SSVS* s, const char* k){ return s->present_plain(k); },
                [&](SSVS* s, const char* k){ return s->present_denoise(k, theta); });

            // Tailored: mem bytes total (3 internal layers).
            run_method(mem, "Tailored",
                [&]{ return new Tailored((int)(mem * 1024), arr); },
                [](Tailored* s, const char* k, int c){ s->Insert(k, c); },
                [](Tailored* s, const char* k){ return s->present_plain(k); },
                [&](Tailored* s, const char* k){ return s->present_denoise(k, theta); });
        }

        // ---------------- write results for this dataset ----------------
        ofstream out(ds.outfile);
        out << "False-positive rate (membership) before/after denoise, theta=" << theta << endl;
        out << "Dataset: " << ds.name << endl;
        out << "FPR = fraction of " << neg.size() << " never-inserted keys judged present." << endl;
        out << "  before = raw estimate != 0 ;  after = estimate > theta*noise_floor." << endl;
        out << "Data: " << ds.path << " first " << number << " packets, LOOP_NUM=" << repeat << "." << endl;
        out << endl;
        out << "Memory(KB)\tMethod\tFPR_before\tFPR_after" << endl;
        for (auto const& r : results)
            out << r.mem << "\t" << r.method << "\t"
                << r.fpr_before << "\t" << r.fpr_after << endl;
        out.close();
        cout << "\nResults for " << ds.name << " saved to " << ds.outfile << endl;
    }

    cout << "\nAll datasets complete." << endl;
    return 0;
}
