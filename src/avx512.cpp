#include "filter.hpp"
#include <immintrin.h>
namespace kr {
unsigned avx512(const Bounds& b,float x,float y,float z,float ex,float ey,float ez){
    auto le=[](const float* a,float d){return _mm512_cmp_ps_mask(_mm512_load_ps(a),_mm512_set1_ps(d),_CMP_LE_OQ);};
    auto ge=[](const float* a,float d){return _mm512_cmp_ps_mask(_mm512_load_ps(a),_mm512_set1_ps(d),_CMP_GE_OQ);};
    return b.mask&le(b.lx,x+ex)&ge(b.hx,x-ex)&le(b.ly,y+ey)&ge(b.hy,y-ey)&le(b.lz,z+ez)&ge(b.hz,z-ez);
}
}
