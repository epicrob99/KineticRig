#include "filter.hpp"
#include <immintrin.h>
namespace kr {
unsigned avx2(const Bounds& b,float x,float y,float z,float ex,float ey,float ez){
    unsigned hits=0;
    for(int k=0;k<16;k+=8){
        auto le=[](const float* a,float d){return _mm256_cmp_ps(_mm256_load_ps(a),_mm256_set1_ps(d),_CMP_LE_OQ);};
        auto ge=[](const float* a,float d){return _mm256_cmp_ps(_mm256_load_ps(a),_mm256_set1_ps(d),_CMP_GE_OQ);};
        auto xx=_mm256_and_ps(le(b.lx+k,x+ex),ge(b.hx+k,x-ex));
        auto yy=_mm256_and_ps(le(b.ly+k,y+ey),ge(b.hy+k,y-ey));
        auto zz=_mm256_and_ps(le(b.lz+k,z+ez),ge(b.hz+k,z-ez));
        hits|=unsigned(_mm256_movemask_ps(_mm256_and_ps(xx,_mm256_and_ps(yy,zz))))<<k;
    }
    return hits&b.mask;
}
}
