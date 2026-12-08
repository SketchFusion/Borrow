#pragma once
#include "params-coding.h"
#include "MurmurHash.h"
#include<bits/stdc++.h>
#include "sketch.h"

using namespace std;

class CodingSketch :public class_sketches{
    public:
    class Layer{
        char *counter;
        char *bitmap;
        int len,bit,mx,d,hashseed,level;
        Layer*upper;
	    uint32_t (*hash)(const void*, int, uint32_t);
        int askbit(int pos){
            char*p=bitmap;int k;
            k=pos>>3;
            p+=k;pos=pos&7;
            pos=7-pos;
            return (p[0]>>pos)&1;
        }
        void coverbit(int pos,int c){
            if(c>1||c<0||pos>len){
                fprintf(stderr,"%d coverbit error %d %d",level,pos,c);
                exit(-1);
            }
            char*p=bitmap;int k;
            k=pos>>3;
            p+=k;pos=pos&7;
            pos=7-pos;
            k=c<<pos;
            p[0]=(p[0]&CODING_cov0[pos])^k;
        }
        int ask(int pos){
            char*p=counter;int k;
            pos*=bit;
            k=pos>>3;
            p+=k;pos=pos&7;
            k=0;
            pos=7-pos;
            for(int i=0;i<bit;i++){
                k<<=1;
                k+=(p[0]>>pos)&1;
                pos--;
                if(pos<0)p++,pos=7;
            }
            return k;
        }
        void cover(int pos,int c){
            if(c>mx||c<0||pos>len){
                fprintf(stderr,"%d cover error %d %d\n",level,pos,c);
                if (c>mx) 
                {
                    fprintf(stderr,"reason 1, c=%d, mx=%d\n",c,mx);
                }
                if (c<0) 
                {
                    fprintf(stderr,"reason 2, c=%d\n",c);
                }
                if (pos>len) 
                {
                    fprintf(stderr,"reason 3, pos=%d, len=%d\n",pos,len);
                }
                exit(-1);
            }
            // printf("cover %d %d\n",pos,c);
            char*p=counter;int k;
            pos*=bit;
            k=pos>>3;
            p+=k;pos=pos&7;
            pos=7-pos;
            for(int i=bit-1;i>=0;i--){
                k=((c>>i)&1)<<pos;
                p[0]=(p[0]&CODING_cov0[pos])^k;
                pos--;
                if(pos<0)p++,pos+=8;
            }
        }
    public:
        Layer(int _w=0,int _bit=1,int _d=3,int _hashseed=1000,Layer*up=NULL,int _id=0){
            len=_w/(_bit);
            bit=_bit;
            d=_d;
            hashseed=_hashseed;
            counter=new char[len*bit/8+8]();
            bitmap=new char[len/8+8]();
            upper=up;
            level=_id;
            hash=MurmurHash32;
            mx=(1<<(bit))-1;
            fin = nullptr;
        }
        int Len(){return len;}
        void reset() {
            if(counter) memset(counter, 0, len * bit / 8 + 8);
            if(bitmap) memset(bitmap, 0, len / 8 + 8);
            // fin 不需要在这里 reset，Fin 会重新 new
        }
        void Insert(int pos,int k){
            int nw=ask(pos);
            if(nw+k>mx){
                if(upper != NULL) {
                    for(int index,i=0;i<d;i++){
                        index=((unsigned)MurmurHash32(&pos,4, hashseed+i))%upper->Len();
                        upper->Insert(index,1);
                    }
                }
                k-=mx+1;
                coverbit(pos,1);
            }
            cover(pos,nw+k);
        }
        int *fin;
        void Fin(int*&thislayer,int&thislen){
            thislen=len;
            if(fin) delete[] fin;
            fin=new int[len]();
            thislayer=fin;
            for(int k=0;k<len;k++)
                thislayer[k]=ask(k);
            int*uplayer,uplen;
            if(upper!=NULL)upper->Fin(uplayer,uplen);
            else return;
            
            int *id=new int[uplen]();
            int *have=new int[uplen]();
            int i,k;
            for(k=0;k<len;k++) {
                if(askbit(k)) {
                    for(int index,i=0;i<d;i++){
                        index=((unsigned)MurmurHash32(&k,4, hashseed+i))%uplen;
                        id[index]^=k;
                        have[index]++;
                    }
                }
            }
            queue<int>q;
            while(!q.empty())q.pop();
            again:
            for(k=0;k<uplen;k++)if(have[k]==1)q.push(k);
            while(!q.empty()){
                k=q.front();q.pop();
                if(have[k]!=1)continue;
                int val=uplayer[k];
                k=id[k];
                fin[k]+=val*(mx+1);
                coverbit(k,0);
                for(int index,i=0;i<d;i++){
                    index=((unsigned)MurmurHash32(&k,4, hashseed+i))%uplen;
                    id[index]^=k;
                    have[index]--;
                    uplayer[index]-=val;
                    if(have[index]==1)q.push(index);
                }
            }
            for(k=0;k<len;k++){
                if(askbit(k)){
                    bool hopek=0;
                    for(int index,i=0;i<d;i++){
                        index=((unsigned)MurmurHash32(&k,4, hashseed+i))%uplen;
                        if(uplayer[index]==0)hopek=1;
                    }
                    if(hopek){
                        coverbit(k,0);
                        for(int index,i=0;i<d;i++){
                            index=((unsigned)MurmurHash32(&k,4, hashseed+i))%uplen;
                            id[index]^=k;
                            have[index]--;
                            if(have[index]==1)q.push(index);
                        }
                    }
                }
            }
            if(!q.empty())goto again;
            delete[] id;
            delete[] have;
        }
    }layer[8];
    int w,d,hashseed;bool unzip=0;
    int*counter;int len;
    int *c0;
public:
    CodingSketch(int total_mem_bytes, int _d, int _hashseed = 1000) {
        w = total_mem_bytes * 8; 
        d = _d;
        hashseed = _hashseed;

        int sz1 = total_mem_bytes * 0.15;
        int sz2 = total_mem_bytes * 0.10;
        int sz3 = total_mem_bytes * 0.05;
        int sz4 = total_mem_bytes * 0.05;
        int sz5 = total_mem_bytes * 0.05;
        int sz0 = total_mem_bytes - (sz1 + sz2 + sz3 + sz4 + sz5);

        layer[0] = Layer(sz0 * 8, 4, 3, hashseed, &layer[1], 0);
        layer[1] = Layer(sz1 * 8, 3, 3, hashseed * 2, &layer[2], 1);
        layer[2] = Layer(sz2 * 8, 3, 3, hashseed * 3, &layer[3], 2);
        layer[3] = Layer(sz3 * 8, 2, 3, hashseed * 4, &layer[4], 3);
        layer[4] = Layer(sz4 * 8, 2, 3, hashseed * 5, &layer[5], 4);
        layer[5] = Layer(sz5 * 8, 10, 3, hashseed * 6, NULL, 5);
        
        c0 = new int[layer[0].Len()]();
        unzip = 0;
        counter = nullptr;
    }

    void reset_stats() override {
        for(int i=0; i<6; ++i) {
            layer[i].reset();
        }
        if (c0) memset(c0, 0, sizeof(int) * layer[0].Len());
        unzip = 0;
        // 注意：layer[0].Fin 会分配 counter。
        // 这里我们不需要标记 unzip 为 0，下一次查询会重新 Fin
        counter = nullptr; 
    }

	void Insert(const char* str, int c = 1){
		int index_l0[CODING_MAX_HASH_NUM];
		for (int i = 0; i < d; i++){
			index_l0[i] = ((unsigned)MurmurHash32(str, 13, hashseed + i)) % layer[0].Len();
            layer[0].Insert(index_l0[i],c);
            c0[index_l0[i]]+=c;
		}
	}
	int Query(const char* str){
        if(unzip==0){
            layer[0].Fin(counter,len);
            unzip=1;
        }
		int res=INT_MAX;
		for (int  i=0;i<d;i++){
			int idx = ((unsigned)MurmurHash32(str, 13, hashseed + i)) % len;
			res=min(res, counter[idx]);
		}
		return res;
	}

    int Query_denoise(const char *str, double theta = 5.0) {
        int res_original = Query(str);
        int global_min_noise = INT_MAX;
        int K = 1; 

        for (int i = 0; i < d; i++) {
            int idx = ((unsigned)MurmurHash32(str, 13, hashseed + i)) % len;
            int local_min_noise = INT_MAX;
            for (int k = 1; k <= K; k++) {
                int pos = (idx + k) % len;
                local_min_noise = min(local_min_noise, counter[pos]);
            }
            global_min_noise = min(global_min_noise, local_min_noise);
        }

        if (global_min_noise != INT_MAX && (double)res_original > theta * global_min_noise) {
            return max(0, res_original - global_min_noise);
        }
        return res_original;
    }

    void borrow_insert(const char *str, int c) override { Insert(str, c); }
    int borrow_query(const char *str) override { return Query(str); }
    int borrow_query_with_noise(const char *str, double theta) override { return Query_denoise(str, theta); }
    int Query1(const char *str) override { return Query(str); }
    void Insert1(const char * str) override { Insert(str, 1); }
    int sead_query(const char* str) override { return Query(str); }
    void sead_insert(const char *str, int c) override { Insert(str, c); }
    int sead_query_denoise(const char* str, double theta) override { return Query_denoise(str, theta); }
};
