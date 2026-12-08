#ifndef CBF_BORROW_H
#define CBF_BORROW_H

#pragma once
#include <algorithm>
#include <cstring>
#include "sketch.h"
#include <string.h>
#include "bobhash.h"
#include "borrow.h"
#include <iostream>
#include "params.h"
#include <cstdint>
using namespace std;

// Counting Bloom Filter with Borrow counters (user-supplied). Adapted to the
// class_sketches interface used by this codebase:
//   * borrow_query_with_noise now takes the theta parameter required by the
//     base class (was hardcoded 5.0); default stays 5.0.
//   * Missing pure-virtual overrides added (Query1, Query_denoise,
//     sead_query_denoise) and the declared destructor is defined.
// Insert:  borrow_insert()          -> borrow counter array
// Query:   borrow_query()           -> membership without denoise
//          borrow_query_with_noise()-> membership with theta denoise
class CBF : public class_sketches {
private:
    BOBHash *bobhash[20];
    int index[20];
    borrow_c *counter[20];
    int *int_counter[20];
    int w, d;
    int MAX_CNT = 2147483647;
    int counter_index_size;
    uint64_t hash_value;
public:
    CBF(int _w, int _d) {  // w = per-row width, d = number of hash functions
        counter_index_size = 20;
        w = _w;
        d = _d;
        // The borrow insert/query paths read counter[i][index+1..+3] without
        // wrapping (matching the reference implementation). Pad each row by a
        // few zero cells so index==w-1 never reads out of bounds -- the padding
        // is never hashed into, so it only ever contributes zero neighbours.
        const int PAD = 4;
        for (int i = 0; i < d; i++) {
            counter[i] = new borrow_c[w + PAD];
            memset(counter[i], 0, sizeof(borrow_c) * (w + PAD));
            bobhash[i] = new BOBHash(i + 1000);
            int_counter[i] = new int[w + PAD];
            memset(int_counter[i], 0, sizeof(int) * (w + PAD));
        }
    }
    // insert function for int counters
    void Insert(const char *str, int c) {
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            if (int_counter[i][index[i]] + c <= MAX_CNT) {
                int_counter[i][index[i]] += c;
            }
        }
    }
    // query function for int counters
    int Query(const char *str) {
        int min_value = MAX_CNT;
        int temp;
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            temp = int_counter[i][index[i]];
            min_value = temp < min_value ? temp : min_value;
        }
        return min_value;
    }
    // delete function for int counters
    void Delete(const char *str, int c) {
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            int_counter[i][index[i]] -= c;
        }
    }

    void borrow_insert(const char *str, int c) {
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            int sign_bits = get_signbits(counter[i][index[i]]);
            int used_bits = COUNTER_SIZE - l_sign - sign_bits;
            int borrow_bits = get_signbits(counter[i][index[i] + 1]);
            LL value = get_val(counter[i][index[i]]);
            if (((borrow_bits == 1) && ((counter[i][index[i] + 1] & co_high_bit) == 0)) ||
                ((borrow_bits == 3) && ((counter[i][index[i] + 1] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) ||
                ((borrow_bits == 6) && ((counter[i][index[i] + 1] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))) {
                big_adding(counter[i][index[i]], counter[i][index[i] + 1]);
            } else {
                if (value == ((1 << used_bits) - 1)) {
                    bool m = add_next(counter[i][index[i] + 1], counter[i][index[i] + 2]);
                    if (m == true) {  // borrow once
                        after_borrow(counter[i][index[i]]);
                    } else if (m == false) {  // again borrow
                        bool n = again_borrow(counter[i][index[i] + 1], counter[i][index[i] + 2], counter[i][index[i] + 3]);
                        if (n == true) {
                            after_again_borrow(counter[i][index[i] + 1]);
                            after_borrow(counter[i][index[i]]);
                        } else if (n == false) {
                            if (borrow_bits != 0) {
                                before_big_adding(counter[i][index[i]], counter[i][index[i] + 1]);
                            }
                        }
                    }
                } else {
                    add_one(counter[i][index[i]]);
                }
            }
        }
    }

    int borrow_query(const char *str) {
        LL min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
        LL temp;
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            temp = get_true_value(counter[i][index[i]], counter[i][index[i] + 1]);
            min_value = min(min_value, temp);
        }
        return min_value;
    }

    // Membership with theta-denoise. theta parameter added to match the base
    // class signature (original hardcoded 5.0). Same K=1 neighbour noise floor.
    int borrow_query_with_noise(const char *str, double theta = 5.0) override {
        LL min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
        LL global_min_noise = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
        int K = 1;  // number of neighbour counters

        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            LL curr_true_val = get_true_value(counter[i][index[i]], counter[i][(index[i] + 1) % w]);
            min_value = min(min_value, curr_true_val);

            LL local_min_noise = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
            for (int k = 1; k <= K; k++) {
                int pos1 = (index[i] + k) % w;
                int pos2 = (index[i] + k + 1) % w;
                LL neighbor_val = get_true_value(counter[i][pos1], counter[i][pos2]);
                local_min_noise = min(local_min_noise, neighbor_val);
            }
            global_min_noise = min(global_min_noise, local_min_noise);
        }

        LL threshold = static_cast<LL>(theta * global_min_noise);
        LL result;
        if (min_value > threshold) {
            result = max(min_value - global_min_noise, (LL)0);
        } else {
            result = min_value;
        }
        return static_cast<int>(result);
    }

    // ---- pure-virtual overrides required by class_sketches ----
    int Query1(const char *str) override { return Query(str); }
    int Query_denoise(const char *str, double theta = 5.0) override {
        return borrow_query_with_noise(str, theta);
    }

    // ===== Membership variants for the FPR experiment =====================
    // "Present" is decided by the theta*noise gate rather than raw non-zero,
    // so denoising can actually suppress false positives. These are separate
    // from the frequency queries above so the ARE-based experiments that use
    // borrow_query_with_noise() / Query_denoise() are unaffected.
    //   present_plain    : present iff the raw min counter > 0.
    //   present_denoise  : present iff the min counter survives the
    //                      theta*noise floor (i.e. > theta*noise). A key whose
    //                      signal is within theta*noise is judged noise -> absent.
    bool present_plain(const char *str) {
        return borrow_query(str) != 0;
    }
    bool present_denoise(const char *str, double theta = 5.0) {
        LL min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
        LL global_min_noise = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
        int K = 1;
        for (int i = 0; i < d; i++) {
            index[i] = (bobhash[i]->run(str, strlen(str))) % w;
            LL curr = get_true_value(counter[i][index[i]], counter[i][(index[i] + 1) % w]);
            min_value = min(min_value, curr);
            LL local_noise = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
            for (int k = 1; k <= K; k++) {
                int p1 = (index[i] + k) % w, p2 = (index[i] + k + 1) % w;
                local_noise = min(local_noise, get_true_value(counter[i][p1], counter[i][p2]));
            }
            global_min_noise = min(global_min_noise, local_noise);
        }
        // present iff signal exceeds the theta*noise gate
        return (double)min_value > theta * (double)global_min_noise;
    }

    inline void sead_insert(const char *str, int c) override {}
    inline int sead_query(const char *str) override { return 0; }
    inline int sead_query_denoise(const char *str, double theta = 5.0) override { return 0; }

    void check(const char *str) override {
        int result[22];
        cout << "[[";
        for (int i = 0; i < d; ++i) {
            int pos = (bobhash[i]->run(str, strlen(str))) % w;
            int sign_y = get_signbits(counter[i][pos + 1]);
            if (sign_y == 0) {
                result[i] = get_val(counter[i][pos]);
            } else if (get_borrow_val(counter[i][pos + 1]) >= (1 << (sign_y - 2))) {
                result[i] = (get_borrow_val(counter[i][pos + 1]) << (COUNTER_SIZE - l_sign - get_signbits(counter[i][pos]))) + get_val(counter[i][pos]);
            } else {
                result[i] = big_get_val(counter[i][pos], counter[i][pos + 1]);
            }
            bprint(counter[i][pos]);
            bprint(counter[i][pos + 1]);
        }
        for (int i = 0; i < d; ++i) cout << result[i] << " ";
        cout << "]]" << endl;
    }

    ~CBF() {
        for (int i = 0; i < d; i++) {
            delete[] counter[i];
            delete[] int_counter[i];
            delete bobhash[i];
        }
    }
};

#endif /* CBF_BORROW_H */
