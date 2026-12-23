#pragma once
namespace kr {
struct alignas(64) Bounds {
    float lx[16],ly[16],lz[16],hx[16],hy[16],hz[16];
    float minX,minY,minZ,maxX,maxY,maxZ;
    unsigned mask;
};
using Filter=unsigned(*)(const Bounds&,float,float,float,float,float,float);
unsigned avx2(const Bounds&,float,float,float,float,float,float);
unsigned avx512(const Bounds&,float,float,float,float,float,float);
}
