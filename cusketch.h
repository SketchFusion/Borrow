#pragma once
#include <cstdint>
#include "borrow.h"
#include <algorithm>
#include <cstring>
#include <string.h>
#include "bobhash.h"
#include "params.h"
#include "sketch.h"
#include <iostream>


using namespace std;

// including the operations of CU: Insert, Delete and Query; including the operations of dynamic version of CU: dynamic_sead_insert, dynamic_sead_query; 
// including the operations of static version of CU: static_sead_insert, static_sead_query. check function is used to debug and output str's corresponding
// hash table content.
class CUSketch:public class_sketches
{
private:
    BOBHash * bobhash[20];
    int index[20];
    borrow_c* borrow_counter[20];
    int* int_counter[20];
    int w, d;
   
    int counter_index_size;
    uint64_t hash_value;

public:
    CUSketch(int _w, int _d)
    {
        counter_index_size = 20;
        w = _w;
        d = _d;

        for(int i = 0; i < d; i++)
        {
            int_counter[i] = new int[w];
            memset(int_counter[i], 0, sizeof(int) * w);
            
            borrow_counter[i] = new borrow_c[w];
            memset(borrow_counter[i], 0, sizeof(borrow_c) * w);
            bobhash[i] = new BOBHash(i + 1000);
        }          
    }
    //insert function for int counters
	void Insert(const char *str, int c) {
		int min_value = MAX_INT_CNT;
		int temp;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = int_counter[i][index[i]];
			min_value = temp < min_value ? temp : min_value;
		}
		if (min_value + c >= MAX_INT_CNT)
			for (int i = 0; i < d; i++)
			{
				int_counter[i][index[i]] = MAX_INT_CNT;
				return;
			}
		for (int i = 0; i < d; i++)
		{
			if (int_counter[i][index[i]] == min_value) {
				int_counter[i][index[i]] += c;
			}
			else if (int_counter[i][index[i]] < min_value + c) {
				int_counter[i][index[i]] = min_value + c;
			}
		}
	}
	//query function for counters of int data type
	int Query(const char *str)
	{
		int min_value = MAX_INT_CNT;
		int temp;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = int_counter[i][index[i]];
			min_value = temp < min_value ? temp : min_value;
		}
		return min_value;
	}
	//insert function for borrow
	void borrow_insert(const char *str, int c) { 
		int min_value = (1 << ((COUNTER_SIZE - l_sign)*2)) - 1;
		int temp;
		int index_value1, index_value2, index_value3;
		int counter_value;
		int own_counter_value;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			min_value = temp < min_value ? temp : min_value;
		}
		
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			counter_value = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
								
			if (counter_value == min_value) {
			
			int sign_bits = get_signbits(borrow_counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(borrow_counter[i][index[i] + 1]);
			LL value = get_val(borrow_counter[i][index[i]]);
			if(((borrow_bits == 1 ) && ((borrow_counter[i][index[i]+1] & co_high_bit) == 0)) || ((borrow_bits == 3 ) && ((borrow_counter[i][index[i]+1] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) || ((borrow_bits == 6 ) && ((borrow_counter[i][index[i]+1] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))){	
					big_adding(borrow_counter[i][index[i]], borrow_counter[i][index[i]+1]);
			}
			else{
					if(value == ((1 << used_bits) - 1)){										
						bool m = add_next(borrow_counter[i][index[i] + 1], borrow_counter[i][index[i] + 2]);
						if(m == true){//borrow once														
							after_borrow(borrow_counter[i][index[i]]);																						
						}
						else if(m == false){//again borrow									
							bool n = again_borrow(borrow_counter[i][index[i]+1], borrow_counter[i][index[i]+2], borrow_counter[i][index[i]+3]);							
							if(n == true){																								
								after_again_borrow(borrow_counter[i][index[i]+1]);
								after_borrow(borrow_counter[i][index[i]]);								
							}
							else if(n == false){
								if(borrow_bits != 0){
									before_big_adding(borrow_counter[i][index[i]], borrow_counter[i][index[i]+1]);
								}								
							}
						}	
					}
					else {
						add_one(borrow_counter[i][index[i]]);
					}
			}
			}
		}						
	}
	
	// =====================================================================
	// Borrow-variant inserts for the throughput breakdown (CU first level).
	// The full borrow_insert() above is the "both techniques" bar.
	// Unified, consistent decomposition (same meaning for CU and C-sketch):
	//   borrow_insert_notech : neither technique. Own counter increments
	//      until its used-bits saturate, then stops. No neighbour access.
	//   borrow_insert_idle   : Idle-bits Borrowing only. On overflow it does
	//      a single one-level borrow into the neighbour's idle bits
	//      (add_next + after_borrow); no deep re-borrow / big_adding chain.
	//   borrow_insert (above): both techniques (idle-bits borrowing + the
	//      deep again_borrow / big_adding paths).
	// All three keep CU semantics: only the row-minimum counters advance.
	// =====================================================================
	void borrow_insert_notech(const char *str, int c) {
		int min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
		int temp;
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			min_value = temp < min_value ? temp : min_value;
		}
		for (int i = 0; i < d; i++) {
			int counter_value = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			if (counter_value != min_value) continue;
			int sign_bits = get_signbits(borrow_counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(borrow_counter[i][index[i]]);
			if (value != ((1 << used_bits) - 1))   // own counter not yet full
				add_one(borrow_counter[i][index[i]]);
			// else: saturate, no borrowing
		}
	}

	void borrow_insert_idle(const char *str, int c) {
		int min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
		int temp;
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			min_value = temp < min_value ? temp : min_value;
		}
		for (int i = 0; i < d; i++) {
			int counter_value = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			if (counter_value != min_value) continue;
			int sign_bits = get_signbits(borrow_counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(borrow_counter[i][index[i]]);
			if (value == ((1 << used_bits) - 1)) {
				// single one-level Idle-bits Borrowing, no deep re-borrow
				bool m = add_next(borrow_counter[i][index[i] + 1], borrow_counter[i][index[i] + 2]);
				if (m) after_borrow(borrow_counter[i][index[i]]);
			} else {
				add_one(borrow_counter[i][index[i]]);
			}
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_notech.
	// Pass 1 gathers indices and the row-minimum true value (Conservative
	// Update); pass 2 advances only the minima. The per-row update is the exact
	// scalar notech logic, so counters stay bit-identical to borrow_insert_notech.
	void borrow_insert_notech_simd(const char *str, int c) {
		int idx[20];
		LL tv[20];
		int min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
		for (int i = 0; i < d; i++) {
			idx[i] = (bobhash[i]->run(str, 13)) % w;
			tv[i]  = get_true_value(borrow_counter[i][idx[i]], borrow_counter[i][idx[i] + 1]);
			if (tv[i] < min_value) min_value = tv[i];
		}
		for (int i = 0; i < d; i++) {
			if (tv[i] != min_value) continue;
			int sign_bits = get_signbits(borrow_counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(borrow_counter[i][idx[i]]);
			if (value != ((1 << used_bits) - 1))
				add_one(borrow_counter[i][idx[i]]);
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_idle.
	// Same two-pass Conservative Update; pass-2 update is the exact scalar idle
	// logic (single one-level idle-bits borrow), so counters stay bit-identical
	// to borrow_insert_idle.
	void borrow_insert_idle_simd(const char *str, int c) {
		int idx[20];
		LL tv[20];
		int min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;
		for (int i = 0; i < d; i++) {
			idx[i] = (bobhash[i]->run(str, 13)) % w;
			tv[i]  = get_true_value(borrow_counter[i][idx[i]], borrow_counter[i][idx[i] + 1]);
			if (tv[i] < min_value) min_value = tv[i];
		}
		for (int i = 0; i < d; i++) {
			if (tv[i] != min_value) continue;
			int sign_bits = get_signbits(borrow_counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(borrow_counter[i][idx[i]]);
			if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(borrow_counter[i][idx[i] + 1], borrow_counter[i][idx[i] + 2]);
				if (m) after_borrow(borrow_counter[i][idx[i]]);
			} else {
				add_one(borrow_counter[i][idx[i]]);
			}
		}
	}


	// SIMD-style optimized full borrow insert (the "both techniques" bar),
	// analogous to CMSketch::borrow_insert_simd. Same two-pass Conservative
	// Update as borrow_insert(): first pass finds the row-minimum true value,
	// second pass advances only the minima. The speed-up is on the second pass:
	// flag lookup tables replace the per-row get_signbits()/get_val() overflow
	// check, so the common case (own counter not full, neighbour never lent)
	// across all d rows reduces to a table lookup + compare + increment.
	// Falls back to the exact scalar logic whenever the neighbour has nonzero
	// borrow state (nflag != 0), since the big_adding trigger must be checked
	// before the own-overflow check there. Numerically identical to
	// borrow_insert() (same add_next/again_borrow/big_adding call sequence).
	void borrow_insert_simd(const char *str, int c) {
		static const int own_mask[4] = { 0x3F, 0x1F, 0x07, 0x00 };
		static const int own_max[4]  = {   63,   31,    7,    0  };

		int idx[20], nidx[20];
		int cv[20], nv[20];
		int flag[20], nflag[20];
		LL tv[20];
		int min_value = (1 << ((COUNTER_SIZE - l_sign) * 2)) - 1;

		// pass 1: hash + gather + row-minimum true value (Conservative Update)
		for (int i = 0; i < d; i++) {
			idx[i]   = (bobhash[i]->run(str, 13)) % w;
			nidx[i]  = idx[i] + 1;                       // no wrap, as in scalar
			cv[i]    = borrow_counter[i][idx[i]];
			nv[i]    = borrow_counter[i][nidx[i]];
			flag[i]  = (cv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
			nflag[i] = (nv[i] >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);
			tv[i]    = get_true_value(cv[i], nv[i]);
			if (tv[i] < min_value) min_value = tv[i];
		}

		// pass 2: advance only the counters holding the row minimum
		for (int i = 0; i < d; i++) {
			if (tv[i] != min_value) continue;
			int next_idx = nidx[i];

			if (nflag[i] == 0) {
				// neighbour never lent -> borrow_bits == 0 -> big_adding
				// trigger is false, so go straight to the own-overflow check.
				int cur_count = cv[i] & own_mask[flag[i]];
				if (cur_count < own_max[flag[i]]) {
					borrow_counter[i][idx[i]]++;         // add_one fast path
					continue;
				}
				// own counter full, neighbour free: attempt to borrow.
				int next_idx2 = idx[i] + 2;
				int next_idx3 = idx[i] + 3;
				bool m = add_next(borrow_counter[i][next_idx], borrow_counter[i][next_idx2]);
				if (m) {
					after_borrow(borrow_counter[i][idx[i]]);
				} else {
					bool n = again_borrow(borrow_counter[i][next_idx], borrow_counter[i][next_idx2], borrow_counter[i][next_idx3]);
					if (n) {
						after_again_borrow(borrow_counter[i][next_idx]);
						after_borrow(borrow_counter[i][idx[i]]);
					}
					// borrow_bits == 0 -> the scalar's "else if (borrow_bits
					// != 0) before_big_adding" branch never fires.
				}
				continue;
			}

			// slow path: neighbour has nonzero borrow state -> evaluate the
			// big_adding condition first, exactly as in scalar borrow_insert.
			int next_idx2 = idx[i] + 2;
			int next_idx3 = idx[i] + 3;
			int sign_bits = get_signbits(cv[i]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrow_bits = get_signbits(borrow_counter[i][next_idx]);
			LL value = get_val(borrow_counter[i][idx[i]]);

			if (((borrow_bits == 1) && ((borrow_counter[i][next_idx] & co_high_bit) == 0)) ||
			    ((borrow_bits == 3) && ((borrow_counter[i][next_idx] & (3 << (COUNTER_SIZE - l_sign - 2))) == 0)) ||
			    ((borrow_bits == 6) && ((borrow_counter[i][next_idx] & (7 << (COUNTER_SIZE - l_sign - 3))) == 0))) {
				big_adding(borrow_counter[i][idx[i]], borrow_counter[i][next_idx]);
			} else if (value == ((1 << used_bits) - 1)) {
				bool m = add_next(borrow_counter[i][next_idx], borrow_counter[i][next_idx2]);
				if (m) {
					after_borrow(borrow_counter[i][idx[i]]);
				} else {
					bool n = again_borrow(borrow_counter[i][next_idx], borrow_counter[i][next_idx2], borrow_counter[i][next_idx3]);
					if (n) {
						after_again_borrow(borrow_counter[i][next_idx]);
						after_borrow(borrow_counter[i][idx[i]]);
					} else if (borrow_bits != 0) {
						before_big_adding(borrow_counter[i][idx[i]], borrow_counter[i][next_idx]);
					}
				}
			} else {
				add_one(borrow_counter[i][idx[i]]);
			}
		}
	}

	//query function for borrow
	int borrow_query(const char *str) {
		int min_value = (1 << ((COUNTER_SIZE - l_sign)*2)) - 1;
		int temp;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][index[i] + 1]);
			min_value = temp < min_value ? temp : min_value;
		}
		return min_value;

	}

	unsigned long long counter_checksum() {
		unsigned long long sum = 0;
		for (int i = 0; i < d; i++)
			for (int j = 0; j < w; j++)
				sum += (unsigned int)borrow_counter[i][j];
		return sum;
	}

	int borrow_query_with_noise(const char *str, double theta = 5.0) {
		 // 初始化原始最小值
		 LL min_value = (1LL << 60);
		 // 初始化全局最小噪声
		 LL global_min_noise = (1LL << 60);
	 
		 int K = 3;          // 相邻计数器个数
		 // double theta = 30.0; // 阈值系数
	 
		 for (int i = 0; i < d; i++) {
			 index[i] = (bobhash[i]->run(str, 13)) % w;
			 // 1. 计算当前位置的真实值，更新原始最小值
			 LL curr_true_val = get_true_value(borrow_counter[i][index[i]], borrow_counter[i][(index[i] + 1)%w]);
			 min_value = min(min_value, curr_true_val);
	 
			 // 2. 取当前位置后K个相邻计数器的真实值，找局部最小噪声
			 LL local_min_noise = (1LL << 60);
			 for (int k = 1; k <= K; k++) {
				 // 计算第k个相邻位置（取模避免越界）
				 int pos1 = (index[i] + k) % w;
				 int pos2 = (index[i] + k + 1) % w;
				 // 计算相邻位置的真实值
				 LL neighbor_val = get_true_value(borrow_counter[i][pos1], borrow_counter[i][pos2]);
				 // 更新局部最小噪声
				 local_min_noise = min(local_min_noise, neighbor_val);
			 }
	 
			 // 3. 更新全局最小噪声（所有哈希位置的局部最小噪声的最小值）
			 global_min_noise = min(global_min_noise, local_min_noise);
		 }
	 
		 // 4. 阈值判断：决定返回去噪值还是原值
		 LL threshold = static_cast<LL>(theta * global_min_noise);
		 LL result;
		 if (min_value > threshold) {
			 // 当前值大于θ*噪声，返回去噪后的值（确保非负）
			 result = max(min_value - global_min_noise, (LL)0);
		 } else {
			 // 否则返回原始最小值
			 result = min_value;
		 }
	 
		 return static_cast<int>(result);
	 }

	void int_Buckets(){
		int num0 = 0, num1 = 0, num2 = 0, num3 = 0;
		int max_bucket = 0;
		for(int i = 0; i < d; i++)
		{
			for(int j = 0; j < w; ++j)
			{
				int temp3 = int_counter[i][j];
				max_bucket = max_bucket > temp3 ? max_bucket : temp3;
				if(int_counter[i][j] >= ((1 << 16) - 1))
					num3++;
				else if(int_counter[i][j] >= ((1 << 12) - 1))
					num2++;
				else if(int_counter[i][j] >= ((1 << 8) - 1))
					num1++;
				else if(int_counter[i][j] >= ((1 << 4) - 1))
					num0++;
			}
		}
		cout << "MAX bucket nums is " << max_bucket << endl;
		cout << "buckets nums :"<< endl;
		cout << "over 4 bits :" << num0 << endl;
		cout << "over 8 bits :" << num1 << endl;
		cout << "over 12 bits :" <<  num2 <<endl;
		cout << "over 16 bits :" <<  num3 <<endl;
	}
	void borrow_Buckets(){
		int num1 = 0, num2 = 0, num3 = 0;
		int max_bucket = 0;
		for(int i = 0; i < d; i++)
		{
			for(int j = 0; j < w; ++j)
			{
				int temp3 = borrow_counter[i][j];
				max_bucket = max_bucket > temp3 ? max_bucket : temp3;
				if(borrow_counter[i][j] >= ((1 << 16) - 1))
					num3++;
				else if(borrow_counter[i][j] >= ((1 << 12) - 1))
					num2++;
				else if(borrow_counter[i][j] >= ((1 << 8) - 1))
					num1++;
			}
		}
		cout << "MAX bucket nums is " << max_bucket << endl;
		cout << "buckets nums :"<< endl;
		cout << "over 8 bits :" << num1 << endl;
		cout << "over 12 bits :" <<  num2 <<endl;
		cout << "over 16 bits :" <<  num3 <<endl;
	}
	
//debug function
	void check(const char *str) {
		int temp;
		int result[22];
		cout << "[[";
		//check str's correspond hash table content
		for (int i = 0; i<d; ++i) {
			int pos = (bobhash[i]->run(str, strlen(str))) % w;
			result[i] = borrow_counter[i][pos];

		}
		//sort(result, result + d);
		for (auto x : result)cout << x << " ";
		cout << "]]" << endl;
	}
	
    ~CUSketch()
    {
        for(int i = 0; i < d; i++)
        {
            delete[] int_counter[i];
            delete[] borrow_counter[i];
            delete bobhash[i];
        }
    }
	inline void Insert1(const char * str){
		return ;
	}
	inline int Query1(const char *str){
		return 0;
	}
	inline int Query_denoise(const char *str, double theta){
		return 0;
	}
	inline void Delete(const char *str){}
	
	inline int sead_query_denoise(const char* str, double theta){
		return 0;
	}

	// ---------------------------------------------------------------------
	// SEAD on a CU (Conservative Update) first level.
	// Two flavours, matching the CM-figure comparison:
	//   SEAD-S (static)  : fixed-length sign field (SIGN_BITS), value =
	//                       (2^s - 1)*2^COUNT_BITS + c*2^s, probabilistic
	//                       increment with p = 1/2^s. Macro layout reused
	//                       from cmsketch.h (MAKE_COUNTER/GET_SIGN/GET_COUNT).
	//   SEAD-D (dynamic) : unary sign separator -- the number of leading
	//                       1-bits before the first 0 selects the scale, so
	//                       the boundary between sign and value floats with
	//                       the magnitude. Reuses the borrow_c counters[].
	// Conservative update: only the counter(s) holding the current row
	// minimum are advanced, exactly like Insert().
	// ---------------------------------------------------------------------
	static inline int sead_bernoulli(double p) {
		// Realistic per-packet probabilistic draw shared by SEAD-S and SEAD-D;
		// see csketch.h note.
		return ((double)rand() / RAND_MAX) < p;
	}

	// ---- SEAD-S (static) -------------------------------------------------
	static inline LL sead_s_value(uint16_t cnt) {
		uint64_t s = GET_SIGN(cnt);
		uint64_t c = GET_COUNT(cnt);
		if (s == 0) return (LL)c;
		uint64_t base = ((1ULL << s) - 1) * (1ULL << COUNT_BITS);
		uint64_t fine = c * (1ULL << s);
		return (LL)(base + fine);
	}
	void sead_insert(const char *str, int c) {
		// conservative update over the static-SEAD estimated values
		LL min_value = (1LL << 60);
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			LL v = sead_s_value((uint16_t)int_counter[i][index[i]]);
			min_value = v < min_value ? v : min_value;
		}
		for (int i = 0; i < d; i++) {
			LL v = sead_s_value((uint16_t)int_counter[i][index[i]]);
			if (v != min_value) continue;        // CU: advance only the minima
			uint16_t cnt = (uint16_t)int_counter[i][index[i]];
			uint16_t S = GET_SIGN(cnt);
			uint16_t C = GET_COUNT(cnt);
			for (int step = 0; step < c; step++) {
				double p = 1.0 / (1ULL << S);
				if (sead_bernoulli(p)) {
					if (C < COUNT_MAX) C++;
					else if (S < SIGN_MAX) { S++; C = 0; }
				}
			}
			int_counter[i][index[i]] = (int)MAKE_COUNTER(S, C);
		}
	}
	int sead_query(const char* str) {
		LL min_value = (1LL << 60);
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			LL v = sead_s_value((uint16_t)int_counter[i][index[i]]);
			min_value = min(min_value, v);
		}
		return (min_value > INT_MAX) ? INT_MAX : (int)min_value;
	}

	// ---- SEAD-D (dynamic) ------------------------------------------------
	// Counter layout in a COUNTER_SIZE-bit field: a run of `pos` leading
	// 1-bits, then a 0, then the mantissa. value = mantissa<<pos + sum of
	// the saturated lower stages. Probabilistic increment p = 1/2^pos.
	static inline int seadd_pos(borrow_c x) {
		int pos = 0;
		borrow_c delta = sign_high_bit;
		while ((x & delta) && delta) { ++pos; delta >>= 1; }
		return pos;
	}
	static inline LL sead_d_value(borrow_c x) {
		int pos = seadd_pos(x);
		int mant_bits = COUNTER_SIZE - 1 - pos;   // bits after the separating 0
		if (mant_bits < 0) mant_bits = 0;
		LL mant = x & ((1 << mant_bits) - 1);
		LL answer = mant << pos;
		for (int i = 0; i < pos; ++i)
			answer += (LL)((1 << (COUNTER_SIZE - 1 - i)) - 1);
		return answer;
	}
	void seadd_insert(const char *str, int c) {
		LL min_value = (1LL << 60);
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			LL v = sead_d_value(borrow_counter[i][index[i]]);
			min_value = v < min_value ? v : min_value;
		}
		for (int i = 0; i < d; i++) {
			LL v = sead_d_value(borrow_counter[i][index[i]]);
			if (v != min_value) continue;        // CU: advance only the minima
			borrow_c& x = borrow_counter[i][index[i]];
			for (int step = 0; step < c; step++) {
				int pos = seadd_pos(x);
				double p = 1.0 / (1ULL << pos);
				if (sead_bernoulli(p)) {
					int mant_bits = COUNTER_SIZE - 1 - pos;
					borrow_c mant_mask = (mant_bits > 0) ? ((1 << mant_bits) - 1) : 0;
					if ((x & mant_mask) != mant_mask) ++x;       // mantissa not full
					else if (pos < COUNTER_SIZE - 1) {           // promote a stage
						x = (x & ~mant_mask);
						x |= (1 << (COUNTER_SIZE - 1 - pos));    // extend the 1-run
						x &= ~(1 << (COUNTER_SIZE - 2 - pos));   // place the new 0
					}
				}
			}
		}
	}
	int seadd_query(const char* str) {
		LL min_value = (1LL << 60);
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			LL v = sead_d_value(borrow_counter[i][index[i]]);
			min_value = min(min_value, v);
		}
		return (min_value > INT_MAX) ? INT_MAX : (int)min_value;
	}
};
 // CUSKETCH_H
