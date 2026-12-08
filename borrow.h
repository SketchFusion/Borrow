#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/timeb.h>
#include <cstdlib>   
#include <ctime>
#include <iostream>
#include "params.h"

using namespace std;

// Deterministic-mode hook for big_adding()'s probabilistic branch. Default 0
// (off) => normal random behavior. When set to non-zero (verification only),
// big_adding() uses borrow_det_value instead of rand(), so a scalar and a
// SIMD borrow_insert pass over the same input take identical branches and can
// be compared by counter checksum. Defined once here (header-only project).
inline int    borrow_det_mode  = 0;
inline double borrow_det_value = 1.0;   // >= any `add`, so the rand-branch is skipped

void greeting() {
	printf("***************\n");
	printf("**This is BORROW**\n");
	printf("***************\n\n");
	printf("Welcome!\n");
}

void bprint(borrow_c x) { //print binary value of x
	for (int i =COUNTER_SIZE-1; i >= 0; --i) {
		printf("%hhd", (x & (1<<i)) >> i);
	}
	printf("\n");
}

//get value of sign bits
int get_signbits(borrow_c x){
	int sign_bits = 0;
	//borrow_c y=x<0?(~x+1):x;
	borrow_c delta = sign_high_bit; //This variable is used to get the value of certain bit
	for (int i = 1; i <= l_sign; ++i) {
		if (x & delta) {
		    sign_bits += 1<<(l_sign - i);
		}
		delta = delta >> 1;
	}

	if(sign_bits == 1)
	return 1;
	else if(sign_bits == 2)
	return 3;
	else if(sign_bits == 3)
	return 6;
	else 
	return 0; 
	
	/*
	if(sign_bits == 1)
	return 2;
	else if(sign_bits == 2)
	return 4;
	else if(sign_bits == 3)
	return 6;
	else if(sign_bits == 4)
	return 8;
	else if(sign_bits == 5)
	return 9;
	else 
	return 0;
	*/
	//return sign_bits * 2;//
}

//this function returns the value of an 16-bit counter
LL get_val(borrow_c x) {  //get value of own used bits
	int sign_bits = 0;
	int used_bits = 0;
	LL value = 0;
	//borrow_c y=x<0?(~x+1):x; 
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
        value = (((1 << used_bits) - 1) & x);
	return value;
}

LL get_borrow_val(borrow_c x){
	borrow_c delta = co_high_bit;
	int sign_bits = 0;
	LL borrow_value = 0;
	sign_bits = get_signbits(x);
	for (int i = 1; i <= sign_bits; ++i) {
		if (x & delta) {
		    borrow_value += 1<<(sign_bits - i);
		}
		delta = delta >> 1;
	}
	return borrow_value;
}

LL big_get_val(borrow_c x, borrow_c y){
	unsigned short pos = 0;
	LL answer = 0;
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(y);
	used_bits = COUNTER_SIZE - l_sign - get_signbits(x);
	LL x_true = get_val(x) + (get_borrow_val(y) << used_bits);
	if (x_true == 0) return 0;
	pos = __builtin_clz(x_true) - (32 - (sign_bits + used_bits));
	borrow_c ones = (1 << (sign_bits + used_bits - pos - 1)) - 1;
	if(sign_bits == 1){
		answer += ((ones & x_true) << (2 * pos + 1)) + ((1 << (2 * pos + 1)) - 1);
		for (int i = 1; i < (pos + 1); ++i) {
			answer += ((1 << (sign_bits + used_bits + i - 1)) - 1);
		}
	}
	if(sign_bits == 3){
		answer += ((ones & x_true) << (2 * pos)) + ((1 << (2 * pos)) - 1);
		for (int i = 1; i < pos ; ++i) {
			answer += ((1 << (sign_bits + used_bits + i - 1)) - 1);
		}
	}
	if(sign_bits == 6){
		answer += ((ones & x_true) << (2 * pos - 1)) + ((1 << (2 * pos - 1)) - 1);
		for (int i = 1; i < (pos - 1); ++i) {
			answer += ((1 << (sign_bits + used_bits + i - 1)) - 1);
		}
	}
	return answer;
}

LL get_true_value(borrow_c x, borrow_c y){
	LL true_value = 0;
	int sign_y = 0;
	int borrow_y = 0;
	sign_y = get_signbits(y);
	borrow_y = get_borrow_val(y);
	if(sign_y == 0){
		true_value = get_val(x);
	}
	else if((sign_y == 1 && borrow_y != 0) || (sign_y == 3 && borrow_y >= 2) || (sign_y == 6 && borrow_y >= 8)){//get_borrow_val(y) >= (1 << (sign_y - 2))
		true_value = ( get_borrow_val(y) << (COUNTER_SIZE - l_sign- get_signbits(x)) )+ get_val(x);
	}
	else{
		true_value = big_get_val(x, y);
	}
	return true_value;
}

bool add_one(borrow_c& x) {
	int sign_bits = 0;
	int used_bits = 0;
	LL value = 0;
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	value = get_val(x);
	if(value != ((1 << used_bits) - 1)){
		++x;
		return true;
	}
	/*
	else if(!(x & co_high_bit)){
		x += (1 << (COUNTER_SIZE - l_sign));//sign_bits +1
		x &= SIGN_ONES;//set counter bits 0
		x += (borrow_value << (used_bits + 1)) + (1 << used_bits);
		return true;
		
	}
	else if(x & co_high_bit){ //after borrow next 
		//x += (1 << (COUNTER_SIZE - l_sign));
		return false;
	}
	*/	
	return false;
}

bool minus_one(borrow_c& x) {
	LL value = 0;
	value = get_val(x);
	if(value != 0){
		--x;
		return true;
	}	
	return false;
}

bool add_next(borrow_c& x, borrow_c& y){//second counter, third counter
	int sign_bits = 0;
	int used_bits = 0;
	LL value = 0;
	LL borrow_value = 0;
	sign_bits = get_signbits(x);
	int y_sign_bits = get_signbits(y);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	value = get_val(x);
	borrow_value = get_borrow_val(x);
	if(borrow_value != ((1 << sign_bits) - 1)){
	        //cout <<"%%%%%%%%%%"<<endl;
		x += (1 << used_bits);
		return true;
	}
	else{
		if(used_bits == 0)
			return false;
		else if((sign_bits == 0) && (y_sign_bits == 0)  && !(x & (1 << (used_bits - 1))) ){//&& (value !=0 )
			//cout <<"FFFFFFFFFF"<<endl;
			x += (1 << (COUNTER_SIZE - l_sign));//sign + 1
			x -= (borrow_value << used_bits);
			x += co_high_bit;
			return true;
		}
		else if((sign_bits == 1) && (y_sign_bits == 0)  && !(x & (1 << (used_bits - 1))) && !(x & (1 << (used_bits - 2)))){//&& (value !=0 )
			//cout <<"FFFFFFFFFF"<<endl;
			x += (1 << (COUNTER_SIZE - l_sign));//sign + 1
			x -= (borrow_value << used_bits);
			x += second_co_high_bit;
			return true;
		}
		else if((sign_bits == 3) && (y_sign_bits == 0)  && !(x & (1 << (used_bits - 1))) && !(x & (1 << (used_bits - 2))) && !(x & (1 << (used_bits - 3)))){//&& (value !=0 )
			//cout <<"FFFFFFFFFF"<<endl;
			x += (1 << (COUNTER_SIZE - l_sign));//sign + 1
			x -= (borrow_value << used_bits);
			x += third_co_high_bit;
			return true;
		}	
	}
	return false;
}
	
bool minus_next(borrow_c& x){//second counter
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	x -= (1 << used_bits);
	return true;
}

void after_minus(borrow_c& x){
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	x &= ((1 << used_bits ) - 1);//own used bits set 1
	return;
}

void after_borrow(borrow_c& x){
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	x &= (((1 << (sign_bits + l_sign)) - 1) << used_bits);//own used bits set 0
	return;
}

bool again_borrow(borrow_c& s, borrow_c& t, borrow_c& f){//second counter,third counter,forth counter
	int s_sign_bits = 0;
	int t_sign_bits = 0;
	int f_sign_bits = 0;
	s_sign_bits = get_signbits(s);
	t_sign_bits = get_signbits(t);
	f_sign_bits = get_signbits(f);
	int t_used_bits = 0;
	int s_used_bits = 0;
	t_used_bits = COUNTER_SIZE - l_sign - t_sign_bits;
	s_used_bits = COUNTER_SIZE - l_sign - s_sign_bits;
	LL t_value = 0;
	LL s_value = 0;
	t_value = get_val(t);
	s_value = get_val(s);
	LL t_borrow_value = 0;
	t_borrow_value = get_borrow_val(t);
	if(s_sign_bits == 0){//borrow 1
		if(t_sign_bits == 0){//move 1 .
			if((f_sign_bits == 0)  && !(t & (1 << (t_used_bits - 1)))){//&& ( t_value != 0)
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t += co_high_bit;
				return true;
			}
		}
		if(t_sign_bits == 1){//move 2 .
			if((f_sign_bits == 0)  && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2)))){//&& ( t_value != 0)
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t &= SIGN_ONES;
				t += t_value;
				t += (s_value >> (s_used_bits - 1)) << (t_used_bits - 2);
				t += (t_borrow_value << 4);
				return true;
			}
		}
		if(t_sign_bits == 3){//move 3 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3)))){
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t &= SIGN_ONES;
				t += t_value;
				t += (s_value >> (s_used_bits - 1)) << (t_used_bits - 3);
				t += (t_borrow_value << 1);
				return true;
			}
		}
	}
	if(s_sign_bits == 1){//borrow 2
		if(t_sign_bits == 0){//move 1 + 2 .
			if((f_sign_bits == 0)  && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3)))){
				t += ((1 << COUNTER_SIZE - l_sign)*2);//sign+2;
				t += (s_value >> (s_used_bits - 2)) << (t_used_bits - 3);
				return true;
			}
		}
		if(t_sign_bits == 1){//move 2 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2)))){
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t += (s_value >> (s_used_bits - 2)) << (t_used_bits - 2);
				return true;
			}
		}
		if(t_sign_bits == 3){//move 3 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3)))){
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t += (s_value >> (s_used_bits - 2)) << (t_used_bits - 3);
				t -= (t_borrow_value << t_used_bits);
				t += (t_borrow_value << 2);
				return true;
			}
		}	
	}
	if(s_sign_bits == 3){//borrow 3
		if(t_sign_bits == 0){//move 1 + 2 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3)))){
				t += ((1 << COUNTER_SIZE - l_sign)*2);//sign+2;
				t += (s_value & (7 << (s_used_bits - 3))) << (t_used_bits - 3);
				return true;
			}
		}
		if(t_sign_bits == 1){//move 2 + 3 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3))) && !(t & (1 << (t_used_bits - 4))) && !(t & (1 << (t_used_bits - 5)))){
				t += ((1 << COUNTER_SIZE - l_sign)*2);//sign+2;
				t += (s_value >> (s_used_bits - 3));
				t -= (t_borrow_value << t_used_bits);
				t += (t_borrow_value << 3);
				return true;
			}
		}
		if(t_sign_bits == 3){//move 3 .
			if((f_sign_bits == 0) && !(t & (1 << (t_used_bits - 1))) && !(t & (1 << (t_used_bits - 2))) && !(t & (1 << (t_used_bits - 3)))){
				t += (1 << COUNTER_SIZE - l_sign);//sign+1;
				t += (s_value & (7 << (s_used_bits - 3))) << (t_used_bits - 3);
				return true;
			}
		}
	}
	return false;
}

void after_again_borrow(borrow_c& x){//second counter
	int sign_bits = 0;
	int used_bits = 0;
	LL value = 0;
	sign_bits = get_signbits(x);
	used_bits = COUNTER_SIZE - l_sign - sign_bits;
	value = get_val(x);
	if(sign_bits == 0){
		x += (1 << COUNTER_SIZE - l_sign);
		x &= SIGN_ONES;//set counter bits 0
		x += co_high_bit + (value & ((1 << (used_bits - 1)) - 1));
	}
	if(sign_bits == 1){
		x += (1 << COUNTER_SIZE - l_sign);
		x &= SIGN_ONES;//set counter bits 0
		x += second_co_high_bit + (value & ((1 << (used_bits - 2)) - 1));
	}
	if(sign_bits == 3){
		x += (1 << COUNTER_SIZE - l_sign);
		x &= SIGN_ONES;//set counter bits 0
		x += third_co_high_bit + (value & ((1 << (used_bits - 3)) - 1));
	}
}

void before_big_adding(borrow_c& x, borrow_c& y){
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(y);
	used_bits = COUNTER_SIZE - l_sign - get_signbits(x);
	LL y_value = get_val(y);
	y &= SIGN_ONES;
	y += y_value;
	after_borrow(x);
	if(sign_bits == 1){
		x += 1 << (used_bits - 1);
	}
	if(sign_bits == 3){
		y += (1 << (COUNTER_SIZE - l_sign - 3));
	}
	if(sign_bits == 6){
		y += (1 << (COUNTER_SIZE - l_sign - 4));
	}
}

// 需确保已包含以下头文件（若未包含则添加在borrow.h开头）
// #include <cstdlib>
// #include <ctime>
// #include <climits>  // 若__builtin_clz需要

void big_adding(borrow_c& x, borrow_c& y) {
	int pos = 0;   // was unsigned short — same UB risk as big_get_val
	double add = 0;
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(y);
	used_bits = COUNTER_SIZE - l_sign - get_signbits(x);
	int total_bits = sign_bits + used_bits;
	LL y_value = get_val(y);
	LL x_val = get_val(x) + (get_borrow_val(y) << used_bits);
	if (x_val == 0 || total_bits <= 0) return;  // guard: __builtin_clz(0) is UB
	pos = (int)__builtin_clz((unsigned int)x_val) - (32 - total_bits);
	if (pos < 0 || pos >= total_bits) return;  // guard: invalid counter state
	LL x_true = get_val(x) + ((get_borrow_val(y) - (1LL << (sign_bits - pos - 1))) << used_bits);
	LL ones = (1LL << (total_bits - pos - 1)) - 1;  // was int — shift UB when pos large
	if(sign_bits == 1){
		if (2 * pos + 1 >= 63) return;
		add = (double)1 / (1LL << (2 * pos + 1));
	}
	if(sign_bits == 3){
		if (2 * pos >= 63) return;
		add = (double)1 / (1LL << (2 * pos));
	}
	if(sign_bits == 6){
		if (2 * pos - 1 < 0 || 2 * pos - 1 >= 63) return;
		add = (double)1 / (1LL << (2 * pos - 1));
	}		
	//printf("add: %f\n",add);       
   //cout <<"***HHH" << (ones && x_true) <<endl;
   //cout <<"***FFF" <<x_true <<endl;    	
	
	// 初始化随机数种子（仅第一次调用时执行）
	static bool rand_seeded = false;
	if (!rand_seeded) {
		srand((unsigned int)time(nullptr)); // 用系统时间做随机种子
		rand_seeded = true;
	}
	// 替换drand48()：生成0~1之间的随机浮点数
	// borrow_det_mode: when set (verification only), replace the probabilistic
	// draw with a fixed value so scalar and SIMD passes take identical
	// big_adding branches and their counter arrays can be checksum-compared.
	double random_val = borrow_det_mode ? borrow_det_value : ((double)rand() / RAND_MAX);
	
	if ((ones & x_true) != ones) {
		//cout << "~~~~~"<<endl;
		if (random_val < add){ // 替换drand48()为自定义随机值
	        //cout << " ))))" << random_val <<endl; // 同步修改打印的随机值
	        //cout << " <<<" << add <<endl;
			if(get_val(x) != ((1 << used_bits) - 1)){
			//cout << "??????"<<endl;
				++x;
				return;
			}
			else{
				//cout << "////"<<endl;
				y += (1 << (COUNTER_SIZE - l_sign - sign_bits));
				after_borrow(x);
				return;
			}			
		}//printf("x: %d ++\n",x);}	
		//cout << "~~~~~"<<endl;
		return;	
	}
	else{
		if(sign_bits == 1){
			if(used_bits >= (pos + 2 - sign_bits)){
				after_borrow(x);
				x += 1 << (used_bits - pos - 2 + sign_bits);
			}
		}
		if(sign_bits == 3){			
			if(used_bits >= (pos + 2 - sign_bits)){
				y &= SIGN_ONES;
				y += y_value;
				after_borrow(x);
				x += 1 << (used_bits - pos - 2 + sign_bits);
				return;
			}
		}
		if(sign_bits == 6){			
			if(sign_bits >= (pos + 2)){
				after_borrow(x);
				y &= SIGN_ONES;
				y += y_value + (1 << (COUNTER_SIZE - l_sign - pos - 3));
				return;
			}
			else if(used_bits >= (pos + 2 - sign_bits)){
				//cout << "~~~~~"<<endl;
				y &= SIGN_ONES;
				y += y_value;
				after_borrow(x);
				x += 1 << (used_bits - pos - 2 + sign_bits);
				return;
			}
		}
					
	}	
}
/*
void big_adding_second(borrow_c& x, borrow_c& y){//second,third
	unsigned short pos = 0;
	int sign_bits = 0;
	int used_bits = 0;
	sign_bits = get_signbits(y);
	used_bits = COUNTER_SIZE - l_sign - get_signbits(x);
	LL y_value = get_val(y);	
	LL x_val = get_val(x) + (get_borrow_val(y) << used_bits);		
	pos = __builtin_clz(x_val) - (32 - (sign_bits + used_bits));	
	if(sign_bits >= (pos + 2)){
			after_borrow(x);
			y &= SIGN_ONES;
			y += y_value + (1 << (COUNTER_SIZE - l_sign - pos - 2));
			return;
		}
		else if(used_bits >= (pos + 2 - sign_bits)){
			y &= SIGN_ONES;
			y += y_value;
			after_borrow(x);
			x += 1 << (used_bits - pos - 2 + sign_bits);
			return;
		}

}*/
