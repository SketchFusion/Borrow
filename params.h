#pragma once
#include <cstdint>
#include <climits>

// POSIX-style drand48 replacement (the real drand48 is a 48-bit LCG).
// ucrt/MinGW has no drand48; this keeps SEAD-Dynamic faithful to the original
// SEAD source (which used drand48) and faster than rand()%RAND_MAX, so the
// SEAD-D > SEAD-S throughput ordering is preserved.
static inline double sead_drand48() {
	static unsigned long long _sead_lcg = 0x1234ABCD330EULL;
	_sead_lcg = (_sead_lcg * 0x5DEECE66DULL + 0xBULL) & ((1ULL << 48) - 1);
	return (double)_sead_lcg / (double)(1ULL << 48);
}

#define LL long long int

#define LOOP_NUM 5
 
typedef  int borrow_c;  
#define COUNTER_SIZE  8 //8 12 16 24
#define l_sign 2  //2 3 3 4

#define FILTER_SIZE 32
#define MAX_INSERT_PACKAGE 3000000

#define MAX_HASH_NUM 20
#define KEY_LEN 13

#define FILTER_SIZE 32

//#define COUNTER_SIZE 16
//#define SIGN_BITS 2
//#define COUNT_BITS 6
#define LOW_HASH_NUM 4
#define MAX_INT_CNT 2147483647
#define MIN_INT_CNT -1<<31
//#define COUNT_MAX   ((1U << COUNT_BITS) - 1)   
//#define SIGN_MAX    ((1U << SIGN_BITS) - 1)    
// SEAD 计数器配置宏（根据需求调整）
#define COUNT_BITS 2        // 计数部分位数
#define SIGN_BITS 6        // 符号/缩放部分位数
#define COUNT_MAX ((1 << COUNT_BITS) - 1)  // 计数最大值
#define SIGN_MAX ((1 << SIGN_BITS) - 1)    // 缩放最大值

// 从16位计数器中提取 SIGN 和 COUNT（假设 counter 是 uint16_t）
#define GET_SIGN(c) (((uint16_t)c) >> COUNT_BITS)          // 高8位为SIGN
#define GET_COUNT(c) (((uint16_t)c) & ((1 << COUNT_BITS) - 1)) // 低8位为COUNT
// 组合 SIGN 和 COUNT 为16位计数器
#define MAKE_COUNTER(s, c) (((uint16_t)s << COUNT_BITS) | (uint16_t)c)
//#define GET_SIGN(x)   ((x) >> COUNT_BITS)
//#define GET_COUNT(x)  ((x) & COUNT_MAX)
//const int MAX_CNT_CO = (1 << (COUNTER_SIZE - 1 - l_sign)) - 1;
//const int MIN_CNT_CO = -(1 << (COUNTER_SIZE - 1 - l_sign)) + 1;
const int MAX_CNT_CO_P = (1 << (COUNTER_SIZE - l_sign)) - 1;
const int MAX_BORROW_CO = (1 << (COUNTER_SIZE - l_sign) * 2) - 1;
const int SIGN_ONES = ((1 << l_sign) - 1) << (COUNTER_SIZE - l_sign);

const borrow_c sign_high_bit = 1<<(COUNTER_SIZE - 1);  
const borrow_c co_high_bit = 1<<(COUNTER_SIZE - l_sign - 1);
const borrow_c second_co_high_bit = 1<<(COUNTER_SIZE - l_sign - 2);
const borrow_c third_co_high_bit = 1<<(COUNTER_SIZE - l_sign - 3);

