#pragma once
#include "sketch.h"
#include "bobhash.h"
#include <cstring>
#include <algorithm>
using namespace std;

// Size Sketch with Variable Sign (SSVS)
// Each bucket holds two sub-counters (c0/c1) selected by a hash bit.
// Insert: delta = +1/-1 (hash bit 0), j = position (hash bits 2+), sub = hash bit 1.
// Query: reconstruct estimate as delta * sub-counter, take median across d rows.
// The sign cancellation reduces noise without a separate theta threshold.

class SSVS : public class_sketches {
    int d, w;
    int *c0, *c1;   // flat row-major arrays [d * w]
    BOBHash **bobhash;

public:
    SSVS(int total_mem_bytes, int _d) : d(_d) {
        // 2 int counters per bucket per row
        w = total_mem_bytes / (d * 2 * (int)sizeof(int));
        if (w < 1) w = 1;

        c0 = new int[d * w]();
        c1 = new int[d * w]();
        bobhash = new BOBHash*[d];
        for (int i = 0; i < d; i++)
            bobhash[i] = new BOBHash(i * 2 + 101);
    }

    ~SSVS() {
        delete[] c0;
        delete[] c1;
        for (int i = 0; i < d; i++) delete bobhash[i];
        delete[] bobhash;
    }

    void Insert(const char* str, int c = 1) override {
        for (int i = 0; i < d; i++) {
            unsigned int h = bobhash[i]->run(str, 13);
            int delta = (h & 1) ? 1 : -1;
            int j = (h >> 2) % w;
            if (h & 2) c1[i * w + j] += delta * c;
            else       c0[i * w + j] += delta * c;
        }
    }

    int Query(const char* str) override {
        int est[20];
        for (int i = 0; i < d; i++) {
            unsigned int h = bobhash[i]->run(str, 13);
            int delta = (h & 1) ? 1 : -1;
            int j = (h >> 2) % w;
            int val = (h & 2) ? c1[i * w + j] : c0[i * w + j];
            est[i] = delta * val;
        }
        sort(est, est + d);
        int median = (d % 2 == 1) ? est[d / 2] : (est[d/2 - 1] + est[d/2]) / 2;
        return median > 0 ? median : 0;
    }

    int Query_denoise(const char* str, double theta = 5.0) override {
        int est[20];
        int noise[20];
        for (int i = 0; i < d; i++) {
            unsigned int h = bobhash[i]->run(str, 13);
            int delta = (h & 1) ? 1 : -1;
            int j = (h >> 2) % w;
            int sub = (h & 2) ? 1 : 0;
            int val     = sub ? c1[i * w + j]                : c0[i * w + j];
            int val_nbr = sub ? c1[i * w + (j + 1) % w]     : c0[i * w + (j + 1) % w];
            est[i]   = delta * val;
            noise[i] = abs(val_nbr);
        }
        sort(est, est + d);
        int signal = (d % 2 == 1) ? est[d / 2] : (est[d/2 - 1] + est[d/2]) / 2;
        if (signal <= 0) return 0;

        int min_noise = *min_element(noise, noise + d);
        if ((double)signal > theta * min_noise)
            return max(0, signal - min_noise);
        return signal;
    }

    // ===== Membership variants for the FPR experiment =====================
    // present_plain   : median estimate > 0.
    // present_denoise : median signal survives the theta*noise gate. Separate
    //   from Query_denoise() so the frequency experiments are unaffected.
    bool present_plain(const char* str) {
        return Query(str) != 0;
    }
    bool present_denoise(const char* str, double theta = 5.0) {
        int est[20];
        int noise[20];
        for (int i = 0; i < d; i++) {
            unsigned int h = bobhash[i]->run(str, 13);
            int delta = (h & 1) ? 1 : -1;
            int j = (h >> 2) % w;
            int sub = (h & 2) ? 1 : 0;
            int val     = sub ? c1[i * w + j]                : c0[i * w + j];
            int val_nbr = sub ? c1[i * w + (j + 1) % w]      : c0[i * w + (j + 1) % w];
            est[i]   = delta * val;
            noise[i] = abs(val_nbr);
        }
        sort(est, est + d);
        int signal = (d % 2 == 1) ? est[d / 2] : (est[d/2 - 1] + est[d/2]) / 2;
        if (signal <= 0) return false;
        int min_noise = *min_element(noise, noise + d);
        return (double)signal > theta * (double)min_noise;
    }

    void borrow_insert(const char* str, int c) override { Insert(str, c); }
    int borrow_query(const char* str) override { return Query(str); }
    int borrow_query_with_noise(const char* str, double theta) override { return Query_denoise(str, theta); }
    void Insert1(const char* str) override { Insert(str, 1); }
    int Query1(const char* str) override { return Query(str); }
    void sead_insert(const char* str, int c) override { Insert(str, c); }
    int sead_query(const char* str) override { return Query(str); }
    int sead_query_denoise(const char* str, double theta) override { return Query_denoise(str, theta); }
};
