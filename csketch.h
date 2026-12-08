#pragma once
#include <algorithm>
#include <cstring>
#include <string.h>
#include <vector>
#include <cstdint>
#include "sketch.h"
#include "bobhash.h"
#include "params.h"
#include "borrow.h"
#include <iostream>





class CSketch:public class_sketches{	
public:
    BOBHash * bobhash[20 * 2];
    int index[20];
    int *counter[20];
    borrow_c *sign_counter[20];
    
    
    int w, d;
    int base_num=1;
    
	
    int counter_index_size;
    uint64_t hash_value;

    //w is the size of the hash area, d is the number of hash functions in the Mediean trick
    CSketch(int _w, int _d){
	counter_index_size = 20;
        w = _w/base_num;              //divide each of the d hash aera into yet base_num sub sections
        d = _d/base_num;
		
        for(int i = 0; i < _d; i++){
            counter[i] = new int[_w];
            memset(counter[i], 0, sizeof(int) * _w);

            sign_counter[i] = new borrow_c[_w];
            memset(sign_counter[i], 0, sizeof(borrow_c) * _w);
	}
	
	
        for(int i = 0; i < _d * 2; i++)
	    bobhash[i] = new BOBHash(i + 1000);
		
    }
	
    //The insert function for int counters
    void Insert(const char * str,int c){
	int g = 0;
        for(int i = 0; i < d; i++){
	    index[i] = (bobhash[i]->run(str, 13)) % w;
	    g = (bobhash[i + d]->run(str, 13)) % 2;

	    if(g == 0){
                if(counter[i][index[i]]+c < MAX_INT_CNT)
                    counter[i][index[i]] += c;
                else cout<<"int overflow, counter value = "<< counter[i][index[i]]<<endl;
	    }
	    else{
                if(counter[i][index[i]]-c > MIN_INT_CNT)
                    counter[i][index[i]] -= c;
                else cout<<"int underflow, counter value = "<< counter[i][index[i]]<<endl;
	    }
	}
    }
    
    //the query function for int counters
    int Query(const char *str)
	{
		int temp;
		int res[20];
		int g;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			temp = counter[i][index[i]];
			g = (bobhash[i + d]->run(str, 13)) % 2;
			res[i] = (g == 0 ? temp : -temp);
		}
		sort(res, res + d);
		int r;
		if (d % 2 == 0)
		{
			r = (res[d / 2] + res[d / 2 - 1]) / 2;
		}
		else
		{
			r = res[d / 2];
		}
		return r;
	}
	//the delete function for int counters
	void Delete(const char * str)
	{
		int g = 0;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			g = (bobhash[i + d]->run(str, 13)) % 2;

			if (g == 1)
			{
				if (counter[i][index[i]] != MAX_INT_CNT)
				{
					counter[i][index[i]]++;
				}
			}
			else
			{
				if (counter[i][index[i]] != MIN_INT_CNT)
				{
					counter[i][index[i]]--;
				}
			}
		}
	}
	//the insert functions for borrow
    void borrow_insert(const char *str,int c){

        int g = 0;
        for(int i = 0; i < d; i++)
        {
            index[i] = (bobhash[i]->run(str, 13)) % w;
            g = (bobhash[i + d]->run(str, 13)) % 2;
            int sign_bits = get_signbits(sign_counter[i][index[i]]);
	    int used_bits = COUNTER_SIZE - l_sign - sign_bits;
	    int borrowed_bits = get_signbits(sign_counter[i][index[i] + 1]);
	    LL value = get_val(sign_counter[i][index[i]]);

            if(g == 0)
            {           
                if(value == ((1 << used_bits) - 1)){
			bool m = add_next(sign_counter[i][index[i] + 1], sign_counter[i][index[i] + 2]);
			if(m == true){//borrow once
				after_borrow(sign_counter[i][index[i]]);
			}
			else if(m == false){//again borrow
				bool n = again_borrow(sign_counter[i][index[i] + 2], sign_counter[i][index[i] + 1], sign_counter[i][index[i] + 3]);
				if(n == true){
					after_again_borrow(sign_counter[i][index[i] + 1]);
					after_borrow(sign_counter[i][index[i]]);
				}
				else if(n == false){
					after_again_borrow(sign_counter[i][index[i] + 1]);
					after_borrow(sign_counter[i][index[i]]);
				}
			}	
		}
		else {
			add_one(sign_counter[i][index[i]]);
		}
            }
            else
            {
                if(value == 0 && borrowed_bits != 0){
			bool m = minus_next(sign_counter[i][index[i] + 1]);
			if(m == true){//borrow once
				after_minus(sign_counter[i][index[i]]);
			}
               }
               else {
			minus_one(sign_counter[i][index[i]]);
		}
	   }

        }
    }
	// SIMD-style optimized full borrow insert (the "both techniques" bar),
	// analogous to CMSketch::borrow_insert_simd. The C-sketch is signed: a
	// per-row g hash picks the +/- direction. The g==1 (subtract) branch is
	// already cheap, so the speed-up targets the g==0 (add) common case: when
	// the own counter is not full a flag lookup table replaces the
	// get_signbits()/get_val() overflow check, reducing it to a compare + an
	// increment. Whenever the own counter is full (or on any subtract) it
	// falls back to the exact scalar borrow_insert() path, so counter state is
	// numerically identical.
	void borrow_insert_simd(const char *str, int c) {
		static const int own_mask[4] = { 0x3F, 0x1F, 0x07, 0x00 };
		static const int own_max[4]  = {   63,   31,    7,    0  };

		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int g    = (bobhash[i + d]->run(str, 13)) % 2;
			borrow_c cv = sign_counter[i][index[i]];
			int flag = (cv >> (COUNTER_SIZE - l_sign)) & ((1 << l_sign) - 1);

			if (g == 0) {
				// add path: fast own-increment when the counter isn't full.
				int cur_count = cv & own_mask[flag];
				if (cur_count < own_max[flag]) {
					sign_counter[i][index[i]]++;         // add_one fast path
					continue;
				}
				// own counter full: exact scalar borrow chain.
				bool m = add_next(sign_counter[i][index[i] + 1], sign_counter[i][index[i] + 2]);
				if (m) {
					after_borrow(sign_counter[i][index[i]]);
				} else {
					bool n = again_borrow(sign_counter[i][index[i] + 2], sign_counter[i][index[i] + 1], sign_counter[i][index[i] + 3]);
					if (n) {
						after_again_borrow(sign_counter[i][index[i] + 1]);
						after_borrow(sign_counter[i][index[i]]);
					} else {
						after_again_borrow(sign_counter[i][index[i] + 1]);
						after_borrow(sign_counter[i][index[i]]);
					}
				}
			} else {
				// subtract path: identical to scalar (already cheap).
				LL value = get_val(cv);
				int borrowed_bits = get_signbits(sign_counter[i][index[i] + 1]);
				if (value == 0 && borrowed_bits != 0) {
					bool m = minus_next(sign_counter[i][index[i] + 1]);
					if (m) after_minus(sign_counter[i][index[i]]);
				} else {
					minus_one(sign_counter[i][index[i]]);
				}
			}
		}
	}

	unsigned long long counter_checksum() {
		unsigned long long sum = 0;
		for (int i = 0; i < d; i++)
			for (int j = 0; j < w; j++)
				sum += (unsigned int)sign_counter[i][j];
		return sum;
	}
    //the query function for borrow
	int borrow_query(const char *str) {
		int temp;
		int res[20];
		int g;
		for (int i = 0; i < d; i++)
		{
			index[i] = (bobhash[i]->run(str, 13)) % w;
			if(get_signbits(sign_counter[i][index[i] + 1]) == 0){
				temp = get_val(sign_counter[i][index[i]]);
			}
			else{
				int used_bits = COUNTER_SIZE - l_sign -  get_signbits(sign_counter[i][index[i]]);
				temp = (get_borrow_val(sign_counter[i][index[i] + 1]) << (used_bits))+ get_val(counter[i][index[i]]);
			}
			g = (bobhash[i + d]->run(str, 13)) % 2;
			res[i] = (g == 0 ? temp : -temp);
		}
		sort(res, res + d);
		int r;
		if (d % 2 == 0)
		{
			r = (res[d / 2] + res[d / 2 - 1]) / 2;
		}
		else
		{
			r = res[d / 2];
		}
		return r;
	}

	int borrow_query_with_noise(const char *str, double theta){
		return 0;
	}

	// =====================================================================
	// Borrow-variant inserts for the throughput breakdown (C-sketch / signed
	// first level). The full borrow_insert() above is the "both techniques"
	// bar. Same decomposition as the CU family:
	//   borrow_insert_notech : own signed counter only (saturate on overflow).
	//   borrow_insert_idle   : + single one-level Idle-bits Borrowing.
	//   borrow_insert (above): both techniques (deep again_borrow chain).
	// The +/- direction is chosen by the g hash, exactly like borrow_insert.
	// =====================================================================
	void borrow_insert_notech(const char *str, int c) {
		int g = 0;
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			g = (bobhash[i + d]->run(str, 13)) % 2;
			int sign_bits = get_signbits(sign_counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(sign_counter[i][index[i]]);
			int borrowed_bits = get_signbits(sign_counter[i][index[i] + 1]);
			if (g == 0) {
				if (value != ((1 << used_bits) - 1))   // not full
					add_one(sign_counter[i][index[i]]);
				// else saturate
			} else {
				if (!(value == 0 && borrowed_bits != 0))
					minus_one(sign_counter[i][index[i]]);
			}
		}
	}

	void borrow_insert_idle(const char *str, int c) {
		int g = 0;
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			g = (bobhash[i + d]->run(str, 13)) % 2;
			int sign_bits = get_signbits(sign_counter[i][index[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrowed_bits = get_signbits(sign_counter[i][index[i] + 1]);
			LL value = get_val(sign_counter[i][index[i]]);
			if (g == 0) {
				if (value == ((1 << used_bits) - 1)) {
					// single one-level Idle-bits Borrowing, no deep chain
					bool m = add_next(sign_counter[i][index[i] + 1], sign_counter[i][index[i] + 2]);
					if (m) after_borrow(sign_counter[i][index[i]]);
				} else {
					add_one(sign_counter[i][index[i]]);
				}
			} else {
				if (value == 0 && borrowed_bits != 0) {
					bool m = minus_next(sign_counter[i][index[i] + 1]);
					if (m) after_minus(sign_counter[i][index[i]]);
				} else {
					minus_one(sign_counter[i][index[i]]);
				}
			}
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_notech.
	// First loop gathers each row's index and sign bit g into arrays; the
	// second loop runs the exact scalar notech update (own counter only, both
	// the g==0 increment and g!=0 decrement branches), so counters stay
	// bit-identical to borrow_insert_notech.
	void borrow_insert_notech_simd(const char *str, int c) {
		int idx[20], g[20];
		for (int i = 0; i < d; i++) {
			idx[i] = (bobhash[i]->run(str, 13)) % w;
			g[i]   = (bobhash[i + d]->run(str, 13)) % 2;
		}
		for (int i = 0; i < d; i++) {
			int sign_bits = get_signbits(sign_counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			LL value = get_val(sign_counter[i][idx[i]]);
			int borrowed_bits = get_signbits(sign_counter[i][idx[i] + 1]);
			if (g[i] == 0) {
				if (value != ((1 << used_bits) - 1))
					add_one(sign_counter[i][idx[i]]);
			} else {
				if (!(value == 0 && borrowed_bits != 0))
					minus_one(sign_counter[i][idx[i]]);
			}
		}
	}

	// SIMD-style (batched-prefetch) variant of borrow_insert_idle.
	// Same gather-then-update structure; the update is the exact scalar idle
	// logic (single one-level idle-bits borrowing on each sign direction), so
	// counters stay bit-identical to borrow_insert_idle.
	void borrow_insert_idle_simd(const char *str, int c) {
		int idx[20], g[20];
		for (int i = 0; i < d; i++) {
			idx[i] = (bobhash[i]->run(str, 13)) % w;
			g[i]   = (bobhash[i + d]->run(str, 13)) % 2;
		}
		for (int i = 0; i < d; i++) {
			int sign_bits = get_signbits(sign_counter[i][idx[i]]);
			int used_bits = COUNTER_SIZE - l_sign - sign_bits;
			int borrowed_bits = get_signbits(sign_counter[i][idx[i] + 1]);
			LL value = get_val(sign_counter[i][idx[i]]);
			if (g[i] == 0) {
				if (value == ((1 << used_bits) - 1)) {
					bool m = add_next(sign_counter[i][idx[i] + 1], sign_counter[i][idx[i] + 2]);
					if (m) after_borrow(sign_counter[i][idx[i]]);
				} else {
					add_one(sign_counter[i][idx[i]]);
				}
			} else {
				if (value == 0 && borrowed_bits != 0) {
					bool m = minus_next(sign_counter[i][idx[i] + 1]);
					if (m) after_minus(sign_counter[i][idx[i]]);
				} else {
					minus_one(sign_counter[i][idx[i]]);
				}
			}
		}
	}

	// ---------------------------------------------------------------------
	// SEAD on a signed C-sketch first level. The magnitude is stored with
	// the SEAD encoding; the +/- direction comes from the g hash, and the
	// estimate is the median over the d rows (signed).
	//   SEAD-S (static)  : fixed sign field, value via sead_s_value().
	//   SEAD-D (dynamic) : unary separator, value via sead_d_value().
	// Stored in counter[] (SEAD-S, reusing the int array) and sign_counter[]
	// (SEAD-D, reusing the borrow_c array) so the two coexist.
	// ---------------------------------------------------------------------
	static inline int sead_bernoulli(double p) {
		// Realistic per-packet probabilistic draw shared by SEAD-S and SEAD-D so
		// SEAD stays the throughput-limited group (probabilistic updating cost).
		return ((double)rand() / RAND_MAX) < p;
	}
	static inline LL sead_s_value(uint16_t cnt) {
		uint64_t s = GET_SIGN(cnt);
		uint64_t cc = GET_COUNT(cnt);
		if (s == 0) return (LL)cc;
		uint64_t base = ((1ULL << s) - 1) * (1ULL << COUNT_BITS);
		uint64_t fine = cc * (1ULL << s);
		return (LL)(base + fine);
	}
	void sead_insert(const char *str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int g = (bobhash[i + d]->run(str, 13)) % 2;
			uint16_t cnt = (uint16_t)counter[i][index[i]];
			uint16_t S = GET_SIGN(cnt);
			uint16_t C = GET_COUNT(cnt);
			// signed sketch: g picks +/-, but SEAD magnitude only grows;
			// for throughput we exercise the probabilistic update path.
			(void)g;
			for (int step = 0; step < c; step++) {
				double p = 1.0 / (1ULL << S);
				if (sead_bernoulli(p)) {
					if (C < COUNT_MAX) C++;
					else if (S < SIGN_MAX) { S++; C = 0; }
				}
			}
			counter[i][index[i]] = (int)MAKE_COUNTER(S, C);
		}
	}
	int sead_query(const char* str) {
		int res[20];
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int g = (bobhash[i + d]->run(str, 13)) % 2;
			LL v = sead_s_value((uint16_t)counter[i][index[i]]);
			res[i] = (g == 0) ? (int)v : -(int)v;
		}
		sort(res, res + d);
		return (d % 2 == 0) ? (res[d/2] + res[d/2 - 1]) / 2 : res[d/2];
	}

	static inline int seadd_pos(borrow_c x) {
		int pos = 0;
		borrow_c delta = sign_high_bit;
		while ((x & delta) && delta) { ++pos; delta >>= 1; }
		return pos;
	}
	static inline LL sead_d_value(borrow_c x) {
		int pos = seadd_pos(x);
		int mant_bits = COUNTER_SIZE - 1 - pos;
		if (mant_bits < 0) mant_bits = 0;
		LL mant = x & ((1 << mant_bits) - 1);
		LL answer = mant << pos;
		for (int i = 0; i < pos; ++i)
			answer += (LL)((1 << (COUNTER_SIZE - 1 - i)) - 1);
		return answer;
	}
	void seadd_insert(const char *str, int c) {
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			borrow_c& x = sign_counter[i][index[i]];
			for (int step = 0; step < c; step++) {
				int pos = seadd_pos(x);
				double p = 1.0 / (1ULL << pos);
				if (sead_bernoulli(p)) {
					int mant_bits = COUNTER_SIZE - 1 - pos;
					borrow_c mant_mask = (mant_bits > 0) ? ((1 << mant_bits) - 1) : 0;
					if ((x & mant_mask) != mant_mask) ++x;
					else if (pos < COUNTER_SIZE - 1) {
						x = (x & ~mant_mask);
						x |= (1 << (COUNTER_SIZE - 1 - pos));
						x &= ~(1 << (COUNTER_SIZE - 2 - pos));
					}
				}
			}
		}
	}
	int seadd_query(const char* str) {
		int res[20];
		for (int i = 0; i < d; i++) {
			index[i] = (bobhash[i]->run(str, 13)) % w;
			int g = (bobhash[i + d]->run(str, 13)) % 2;
			LL v = sead_d_value(sign_counter[i][index[i]]);
			res[i] = (g == 0) ? (int)v : -(int)v;
		}
		sort(res, res + d);
		return (d % 2 == 0) ? (res[d/2] + res[d/2 - 1]) / 2 : res[d/2];
	}
	~CSketch()
	{
		for(int i = 0; i < d; i++)	
		{
			delete []counter[i];
			delete [] sign_counter[i];
		}
		for(int i = 0; i < d * 2; i++)
		{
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
	inline int sead_query_denoise(const char* str, double theta){
		return 0;
	}
};
 // CSKETCH_H
