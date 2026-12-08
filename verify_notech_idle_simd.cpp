// verify_notech_idle_simd.cpp — confirm the new batched-prefetch SIMD variants
// (borrow_insert_notech_simd / borrow_insert_idle_simd) produce byte-identical
// counter arrays to their scalar counterparts across CM/CU/C. These paths never
// touch big_adding()'s rand() branch, so a plain checksum compare is exact.
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include "params.h"
#include "cmsketch.h"
#include "cusketch.h"
#include "csketch.h"
using namespace std;

static vector<string> load_packets(const char* fn, int number) {
    vector<string> p; FILE* f = fopen(fn, "rb"); if(!f){cerr<<"open fail\n";return p;}
    char buf[15]; int n=0; while(fread(buf,13,1,f)&&n<number){p.emplace_back(buf,13);n++;} fclose(f); return p;
}

int main() {
    const int number = 3000000;
    const int arr = 4;
    const int w = (int)(200.0 * 1024 * 8 / COUNTER_SIZE / arr);
    auto pkts = load_packets("d:\\Borrow\\pyramid_denoise\\caida18.dat", number);
    if (pkts.empty()) return -1;
    cout << "Loaded " << pkts.size() << " packets.\n";

    auto check = [&](const string& fam, auto make, auto scalar_notech, auto simd_notech,
                     auto scalar_idle, auto simd_idle, auto chk) {
        auto* a = make(); for (auto const& p : pkts) scalar_notech(a, p.c_str()); auto csa = chk(a); delete a;
        auto* b = make(); for (auto const& p : pkts) simd_notech(b, p.c_str());   auto csb = chk(b); delete b;
        auto* c = make(); for (auto const& p : pkts) scalar_idle(c, p.c_str());   auto csc = chk(c); delete c;
        auto* e = make(); for (auto const& p : pkts) simd_idle(e, p.c_str());     auto cse = chk(e); delete e;
        cout << fam << "  notech " << (csa==csb?"MATCH":"MISMATCH")
             << "   idle " << (csc==cse?"MATCH":"MISMATCH") << "\n";
    };

    check("CM",
        [&]{ return new CMSketch(w, arr); },
        [](CMSketch* s, const char* k){ s->borrow_insert_notech(k,1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_notech_simd(k,1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_idle(k,1); },
        [](CMSketch* s, const char* k){ s->borrow_insert_idle_simd(k,1); },
        [](CMSketch* s){ return s->counter_checksum(); });
    check("CU",
        [&]{ return new CUSketch(w, arr); },
        [](CUSketch* s, const char* k){ s->borrow_insert_notech(k,1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_notech_simd(k,1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_idle(k,1); },
        [](CUSketch* s, const char* k){ s->borrow_insert_idle_simd(k,1); },
        [](CUSketch* s){ return s->counter_checksum(); });
    check("C",
        [&]{ return new CSketch(w, arr); },
        [](CSketch* s, const char* k){ s->borrow_insert_notech(k,1); },
        [](CSketch* s, const char* k){ s->borrow_insert_notech_simd(k,1); },
        [](CSketch* s, const char* k){ s->borrow_insert_idle(k,1); },
        [](CSketch* s, const char* k){ s->borrow_insert_idle_simd(k,1); },
        [](CSketch* s){ return s->counter_checksum(); });
    return 0;
}
