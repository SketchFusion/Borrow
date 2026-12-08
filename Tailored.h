//
// Created by QZR on 2023/5/27.
//

#ifndef C_CODE_OURS_FLAG_H
#define C_CODE_OURS_FLAG_H


#include "params.h"
#include <string.h>
#include <iostream>
#include <cmath>
#include "MurmurHash.h"
#include "params.h"
#include "sketch.h"
#include <random>
#include <mmintrin.h>
#include "time.h"
#include <stdio.h>
#include <stdlib.h>


#define Min(a,b) 	((a) < (b) ? (a) : (b))
#define THR		(0x0F)
#define  N  (1<<20)

using namespace std;

/*

random_device rd;
//default_random_engine eng(rd());
std::mt19937 eng(rd());
uniform_real_distribution<float> distr(0, 1);
*/



class Tailored:public class_sketches{
public:    int w, d;
    unsigned  char* counter [MAX_HASH_NUM];
    int COUNTER_SIZE_MAX_CNT = (1 << (COUNTER_SIZE - 1)) - 1;
    int hash_seed;
    uint64_t index[MAX_HASH_NUM];    //index of each d
    int w0,w1,w2;
    int count;
    int h1,h2;
    float p0,p1,p2;


public:
    Tailored(int _w, int _d, int _hash_seed = 1001){
        w0 = _w / 3 ;
        w1 = _w / 3;
        w2 = _w / 3;
        d = 3; // Tailored has 3 layers
        count = 0;
        srand(time(0));
        hash_seed = rand() ;
        counter[0] = new unsigned char[w0]();
        counter[1] = new unsigned char[w1]();
        counter[2] = new unsigned char[w2]();
        h1 = 5;
        h2 = 10;

//
//        int mem_index = 0.2 * (1 << 20);
//        int mem_offset = 0.05 *(1<<20);

        p0 = 1/float(4);
        p1 = 1/float(16);
        p2 = 1/float(32);


    }


    void Insert(const char* str, int c = 1)
    {
        for(int i = 0; i < c; i++){
            count++;
            float p_0 = MurmurHash32(str, KEY_LEN, hash_seed+count) /  float(0xffffffff);
            if (p_0 <= p0){
                uint64_t hash_v_0 = MurmurHash32(str, KEY_LEN, hash_seed+0);
                uint64_t location_0 = hash_v_0 % w0;
                if ( counter[0][location_0] < 0xff){
                    counter[0][location_0]++;
                }
            }

            if (p_0 <= p1){
                uint64_t hash_v_1 = MurmurHash32(str, KEY_LEN, hash_seed+1);
                uint64_t location_1 = hash_v_1 % w1;
                char t1 = counter[1][location_1];
                if ((t1 & (0x1f)) < 0x1f){
                    counter[1][location_1]++ ;
                }
                else{
                    bool flag_1 = false;
                    uint64_t loc_1 = location_1 | 1;
                    int cnt_1 = 1;
                    while (cnt_1 <= h1){
                        t1 = counter[1][loc_1];
    //                counter[1][loc_1] += 0x40;
                        if ((t1 & 0x40) < 0x40){
                            counter[1][loc_1] += 0x40;
                            flag_1 = true;
                            break;
                        }
                        else{
                            uint32_t tmp_1 = loc_1 & (-loc_1);
                            loc_1 = (loc_1 | (tmp_1 << 1)) ^ tmp_1;
                            cnt_1++;
                        }
                    }
                    if (flag_1 == true){
                        counter[1][location_1] -= 0x1f;                          //basic-counter 清0
                        counter[1][location_1] =   counter[1][location_1] | 0x20;
                        int i_1 = 1;
                        loc_1 = location_1 | 1;
                        while (i_1 < cnt_1 ){
                            counter[1][loc_1] += 0x40;
                            counter[1][loc_1] =  counter[1][loc_1]  | 0x80;
                            uint32_t tmp_1 = loc_1 & (-loc_1);
                            loc_1 = (loc_1 | (tmp_1 << 1)) ^ tmp_1;
                            i_1++;
                        }
                    }
                }
            }

            if (p_0 <= p2){
                uint64_t hash_v_2 = MurmurHash32(str, KEY_LEN, hash_seed+2);
                uint64_t location_2 = hash_v_2 % w2;
                char t2 = counter[2][location_2];
                if ((t2 & 0x0f) < 0x0f){
                    counter[2][location_2] ++;
                }
                else{
                    bool flag_2 = false;
                    uint64_t loc_2 = location_2 | 1;
                    int cnt2 = 1;
                    while (cnt2 <=  h2 ){
                        char t2 =  counter[2][loc_2];
                        if ( (t2 & 0x60)  < 0x60 ){
                            counter[2][loc_2] += 0x20;
                            flag_2 = true;
                            break;
                        }
                        else{
                            uint32_t tmp_2 = loc_2 & (-loc_2);
                            loc_2 = (loc_2 | (tmp_2 << 1)) ^ tmp_2;
                            cnt2++;
                        }
                    }

                    if (flag_2 == true){
                        counter[2][location_2] -= 0x0f;
                        counter[2][location_2] =  counter[2][location_2] | 0x10;
                        int i_2 = 1;
                        loc_2 = location_2 | 1;
                        while (i_2 < cnt2){
                            counter[2][loc_2]  += 0x20;
                            counter[2][loc_2] = counter[2][loc_2] | 0x80;
                            uint32_t tmp_2 = loc_2 & (-loc_2);
                            loc_2 = (loc_2 | (tmp_2 << 1)) ^ tmp_2;
                            i_2++;
                        }
                    }
                }
            }
        }
    }




    int Query(const char* str) {
        uint32_t query = UINT32_MAX;
        uint64_t hash_v_0 = MurmurHash32(str, KEY_LEN, hash_seed+0);
        uint64_t location_0 = hash_v_0 % w0;
        char v_0 = counter[0][location_0];
        if( (unsigned char)v_0 < 0xff){
            query = Min((unsigned char)v_0 / p0 ,query);
        }
        uint64_t hash_v_1 = MurmurHash32(str, KEY_LEN, hash_seed+1);
        uint64_t location_1 = hash_v_1 % w1;
        if ((counter[1][location_1] & 0x20) != 0x20){
            int temp_value= counter[1][location_1] & 0x1f;
            query = Min(temp_value / p1 ,query);
        }
        else{
            int temp_value= counter[1][location_1] & 0x1f;
            uint64_t loc = location_1 | 1;
            int cnt_1 = 1;
            while (cnt_1 <= h1){
                char t1 = counter[1][loc];
                temp_value += ((t1 & 0x40) >> 6) * 32 * pow(2,cnt_1 -1);
                uint32_t tmp = loc & (-loc);
                loc = (loc | (tmp << 1)) ^ tmp;
                cnt_1++;
                if ((t1 & 0x80) != 0x80)
                {
                    break;
                }
            }
            if (temp_value < 255){
                query = Min(temp_value / p1 ,query);
            }
        }

        uint64_t hash_v_2 = MurmurHash32(str, KEY_LEN, hash_seed+2);
        uint64_t location_2 = hash_v_2 % w2;

        if ((counter[2][location_2] & 0x10) != 0x10){
            int v_2 = counter[2][location_2] & 0x0f;
            query = Min(v_2/ p2 ,query);
        }
        else{
            int v_2 = counter[2][location_2] & 0x0f;
            uint64_t loc_2 = location_2 | 1;
            int cnt_2 = 1;
            while (cnt_2 <= h2){
                char t2 = counter[2][loc_2];
                v_2 += ((t2  & 0x60) >> 5)* 16 * pow(4,cnt_2-1);
                uint32_t tmp_2 = loc_2 & (-loc_2);
                loc_2 = (loc_2 | (tmp_2 << 1)) ^ tmp_2;
                cnt_2 ++;
                if ((t2 & 0x80) != 0x80){
                    break;
                }
            }
            if (v_2 < pow(2,24)-1){
                query = Min(v_2 /p2 ,query);
            }
        }

        if (query == 0){
            return 1;
        }
        else{
            return query;
        }

    }

    int Query_denoise(const char* str, double theta = 5.0) {
        int original_val = Query(str);
        
        // 估计噪声：从各层中寻找最小邻居值
        float global_min_noise = 1e9;

        // Layer 0 noise
        uint64_t hash_v_0 = MurmurHash32(str, KEY_LEN, hash_seed+0);
        uint64_t location_0 = hash_v_0 % w0;
        int n0_1 = (location_0 > 0) ? counter[0][location_0-1] : counter[0][location_0+1];
        int n0_2 = (location_0 < w0-1) ? counter[0][location_0+1] : counter[0][location_0-1];
        global_min_noise = min(global_min_noise, (float)min(n0_1, n0_2) / p0);

        // Layer 1 noise (simplified: only look at base counters)
        uint64_t hash_v_1 = MurmurHash32(str, KEY_LEN, hash_seed+1);
        uint64_t location_1 = hash_v_1 % w1;
        int n1_1 = (location_1 > 0) ? (counter[1][location_1-1] & 0x1f) : (counter[1][location_1+1] & 0x1f);
        int n1_2 = (location_1 < w1-1) ? (counter[1][location_1+1] & 0x1f) : (counter[1][location_1-1] & 0x1f);
        global_min_noise = min(global_min_noise, (float)min(n1_1, n1_2) / p1);

        // Layer 2 noise (simplified: only look at base counters)
        uint64_t hash_v_2 = MurmurHash32(str, KEY_LEN, hash_seed+2);
        uint64_t location_2 = hash_v_2 % w2;
        int n2_1 = (location_2 > 0) ? (counter[2][location_2-1] & 0x0f) : (counter[2][location_2+1] & 0x0f);
        int n2_2 = (location_2 < w2-1) ? (counter[2][location_2+1] & 0x0f) : (counter[2][location_2-1] & 0x0f);
        global_min_noise = min(global_min_noise, (float)min(n2_1, n2_2) / p2);

        if (original_val > theta * global_min_noise) {
            return max(0, (int)(original_val - global_min_noise));
        }
        return original_val;
    }

    // ===== Membership variants for the FPR experiment =====================
    // Tailored's Query() floors an all-empty estimate to 1 (line ~238), so it
    // can never report "absent" and its membership FPR is trivially 1. For the
    // FPR experiment we use a raw estimate that is allowed to be 0, plus the
    // theta*noise gate for the denoised case. Query() itself is left unchanged
    // so the frequency experiments keep their behaviour.
    int raw_query(const char* str) {
        uint32_t query = UINT32_MAX;
        uint64_t hash_v_0 = MurmurHash32(str, KEY_LEN, hash_seed+0);
        uint64_t location_0 = hash_v_0 % w0;
        char v_0 = counter[0][location_0];
        if ((unsigned char)v_0 < 0xff) {
            query = Min((unsigned char)v_0 / p0, query);
        }
        uint64_t hash_v_1 = MurmurHash32(str, KEY_LEN, hash_seed+1);
        uint64_t location_1 = hash_v_1 % w1;
        if ((counter[1][location_1] & 0x20) != 0x20) {
            int temp_value = counter[1][location_1] & 0x1f;
            query = Min(temp_value / p1, query);
        } else {
            int temp_value = counter[1][location_1] & 0x1f;
            uint64_t loc = location_1 | 1;
            int cnt_1 = 1;
            while (cnt_1 <= h1) {
                char t1 = counter[1][loc];
                temp_value += ((t1 & 0x40) >> 6) * 32 * pow(2, cnt_1 - 1);
                uint32_t tmp = loc & (-loc);
                loc = (loc | (tmp << 1)) ^ tmp;
                cnt_1++;
                if ((t1 & 0x80) != 0x80) break;
            }
            if (temp_value < 255) query = Min(temp_value / p1, query);
        }
        uint64_t hash_v_2 = MurmurHash32(str, KEY_LEN, hash_seed+2);
        uint64_t location_2 = hash_v_2 % w2;
        if ((counter[2][location_2] & 0x10) != 0x10) {
            int v_2 = counter[2][location_2] & 0x0f;
            query = Min(v_2 / p2, query);
        } else {
            int v_2 = counter[2][location_2] & 0x0f;
            uint64_t loc_2 = location_2 | 1;
            int cnt_2 = 1;
            while (cnt_2 <= h2) {
                char t2 = counter[2][loc_2];
                v_2 += ((t2 & 0x60) >> 5) * 16 * pow(4, cnt_2 - 1);
                uint32_t tmp_2 = loc_2 & (-loc_2);
                loc_2 = (loc_2 | (tmp_2 << 1)) ^ tmp_2;
                cnt_2++;
                if ((t2 & 0x80) != 0x80) break;
            }
            if (v_2 < pow(2, 24) - 1) query = Min(v_2 / p2, query);
        }
        // NO floor-to-1: an all-empty estimate returns 0 so absence is possible.
        return (query == UINT32_MAX) ? 0 : (int)query;
    }
    // Noise floor: min neighbour estimate across the three layers (same shape
    // as Query_denoise's noise estimate).
    float noise_floor(const char* str) {
        float g = 1e9;
        uint64_t location_0 = MurmurHash32(str, KEY_LEN, hash_seed+0) % w0;
        int n0_1 = (location_0 > 0) ? counter[0][location_0-1] : counter[0][location_0+1];
        int n0_2 = (location_0 < (uint64_t)w0-1) ? counter[0][location_0+1] : counter[0][location_0-1];
        g = min(g, (float)min(n0_1, n0_2) / p0);
        uint64_t location_1 = MurmurHash32(str, KEY_LEN, hash_seed+1) % w1;
        int n1_1 = (location_1 > 0) ? (counter[1][location_1-1] & 0x1f) : (counter[1][location_1+1] & 0x1f);
        int n1_2 = (location_1 < (uint64_t)w1-1) ? (counter[1][location_1+1] & 0x1f) : (counter[1][location_1-1] & 0x1f);
        g = min(g, (float)min(n1_1, n1_2) / p1);
        uint64_t location_2 = MurmurHash32(str, KEY_LEN, hash_seed+2) % w2;
        int n2_1 = (location_2 > 0) ? (counter[2][location_2-1] & 0x0f) : (counter[2][location_2+1] & 0x0f);
        int n2_2 = (location_2 < (uint64_t)w2-1) ? (counter[2][location_2+1] & 0x0f) : (counter[2][location_2-1] & 0x0f);
        g = min(g, (float)min(n2_1, n2_2) / p2);
        return g;
    }
    bool present_plain(const char* str) {
        return raw_query(str) != 0;
    }
    bool present_denoise(const char* str, double theta = 5.0) {
        int val = raw_query(str);
        if (val == 0) return false;
        return (double)val > theta * (double)noise_floor(str);
    }

    // Stubs for other virtual functions
    void borrow_insert(const char *str, int c) override { Insert(str, c); }
    int borrow_query(const char *str) override { return Query(str); }
    int borrow_query_with_noise(const char *str, double theta = 5.0) override { return Query_denoise(str, theta); }
    int Query1(const char *str) override { return Query(str); }
    int sead_query(const char* str) override { return Query(str); }
    int sead_query_denoise(const char* str, double theta = 5.0) override { return Query_denoise(str, theta); }


//void Delete(const char* str){
//    for (int i = 0; i < d; i++){
//        index[i] =  MurmurHash32(str, KEY_LEN, hash_seed) % w;
//        counter[i][index[i]] --;
//    }
//}



    ~Tailored(){
        for (int i = 0; i < d; i++){
            delete[]counter[i];
        }
    }
};














#endif //C_CODE_OURS_FLAG_H
