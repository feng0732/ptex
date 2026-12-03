/*
PTEX SOFTWARE
Copyright 2014 Disney Enterprises, Inc.  All rights reserved

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

  * Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

  * Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in
the documentation and/or other materials provided with the
distribution.

  * The names "Disney", "Walt Disney Pictures", "Walt Disney Animation
Studios" or the names of its contributors may NOT be used to
endorse or promote products derived from this software without
specific prior written permission from Walt Disney Pictures.

Disclaimer: THIS SOFTWARE IS PROVIDED BY WALT DISNEY PICTURES AND
CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING,
BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF FITNESS FOR A PARTICULAR
PURPOSE, NONINFRINGEMENT AND TITLE ARE DISCLAIMED.
IN NO EVENT SHALL WALT DISNEY PICTURES, THE COPYRIGHT HOLDER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND BASED ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
*/

// Test for PtexWriter::reduce(): generation of reduced-resolution proxy
// textures that keep mesh adjacency, border/edge filtering and meta data
// while limiting per-face resolution.

#include <iostream>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "Ptexture.h"
#include "PtexHalf.h"
#include "PtexUtils.h"

using namespace Ptex;

namespace {

int g_failures = 0;

void check(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << std::endl;
        g_failures++;
    }
}

// Independently reduce packed face data using the same library functions the
// proxy generator uses, so the expected result is computed outside the code
// path under test.
std::vector<std::byte> expectedReduce(MeshType mt, DataType dt, int nchannels,
                                      const std::vector<std::byte>& src, Res srcRes,
                                      Res dstRes)
{
    int pixelSize = DataSize(dt) * nchannels;
    std::vector<std::byte> current = src;
    const void* data = current.data();
    int stride = srcRes.u() * pixelSize;
    Res res = srcRes;
    std::vector<std::byte> out;

    if (mt == mt_triangle) {
        while (res.ulog2 > dstRes.ulog2) {
            Res next((int8_t)(res.ulog2-1), (int8_t)(res.vlog2-1));
            out.resize(next.size64() * pixelSize);
            PtexUtils::reduceTri(data, stride, res.u(), res.v(), out.data(),
                                 next.u()*pixelSize, dt, nchannels);
            current.swap(out);
            data = current.data();
            stride = next.u()*pixelSize;
            res = next;
        }
    }
    else {
        while (res.ulog2 > dstRes.ulog2 && res.vlog2 > dstRes.vlog2) {
            Res next((int8_t)(res.ulog2-1), (int8_t)(res.vlog2-1));
            out.resize(next.size64() * pixelSize);
            PtexUtils::reduce(data, stride, res.u(), res.v(), out.data(),
                              next.u()*pixelSize, dt, nchannels);
            current.swap(out);
            data = current.data();
            stride = next.u()*pixelSize;
            res = next;
        }
        while (res.ulog2 > dstRes.ulog2) {
            Res next((int8_t)(res.ulog2-1), res.vlog2);
            out.resize(next.size64() * pixelSize);
            PtexUtils::reduceu(data, stride, res.u(), res.v(), out.data(),
                               next.u()*pixelSize, dt, nchannels);
            current.swap(out);
            data = current.data();
            stride = next.u()*pixelSize;
            res = next;
        }
        while (res.vlog2 > dstRes.vlog2) {
            Res next(res.ulog2, (int8_t)(res.vlog2-1));
            out.resize(next.size64() * pixelSize);
            PtexUtils::reducev(data, stride, res.u(), res.v(), out.data(),
                               next.u()*pixelSize, dt, nchannels);
            current.swap(out);
            data = current.data();
            stride = next.u()*pixelSize;
            res = next;
        }
    }
    return current;
}

template<typename T>
void fillQuadFace(std::vector<std::byte>& buffer, Res res, int nchan, T one, int seed)
{
    T* p = reinterpret_cast<T*>(buffer.data());
    int ures = res.u(), vres = res.v();
    for (int v = 0; v < vres; v++)
        for (int u = 0; u < ures; u++)
            for (int c = 0; c < nchan; c++) {
                // deterministic, non-constant pattern
                float val = float((u*3 + v*5 + c*7 + seed) & 255) / 255.f;
                p[(v*ures + u)*nchan + c] = T(val * one);
            }
}

template<typename T>
void fillTriFace(std::vector<std::byte>& buffer, Res res, int nchan, T one, int seed)
{
    T* p = reinterpret_cast<T*>(buffer.data());
    int w = res.u();
    for (int v = 0; v < w; v++)
        for (int u = 0; u < w; u++)
            for (int c = 0; c < nchan; c++) {
                float val = float((u*11 + v*13 + c*17 + seed) & 255) / 255.f;
                p[(v*w + u)*nchan + c] = T(val * one);
            }
}

// Compare two packed faces with a small tolerance for integer types.
bool facesMatch(const std::vector<std::byte>& a, const std::vector<std::byte>& b,
                DataType dt, int nchan)
{
    if (a.size() != b.size()) return false;
    if (dt == dt_float) return memcmp(a.data(), b.data(), a.size()) == 0;

    int pixelSize = DataSize(dt) * nchan;
    size_t npixels = a.size() / pixelSize;
    for (size_t i = 0; i < npixels; i++) {
        float fa[8], fb[8];
        ConvertToFloat(fa, a.data() + i*pixelSize, dt, nchan);
        ConvertToFloat(fb, b.data() + i*pixelSize, dt, nchan);
        for (int c = 0; c < nchan; c++) {
            float tol = (dt == dt_uint8 ? 2.f/255.f : 2.f/65535.f);
            if (fa[c] < fb[c] - tol || fa[c] > fb[c] + tol) return false;
        }
    }
    return true;
}

// Build a quad mesh texture exercising non-constant, constant and tiled faces,
// asymmetric resolutions, alpha, border modes and meta data.
void buildQuadSource(const char* path)
{
    // face 0 is large enough to be stored tiled by the writer (TileSize)
    static const Res faceres[] = {
        Res(9, 8),     // tiled on disk, exceeds the limit in u (reduceu path)
        Res(7, 5),     // asymmetric, within limit
        Res(6, 6),     // small subface
        Res(4, 9),     // asymmetric, exceeds the limit in v (reducev path)
        Res(3, 3)      // will be written constant
    };
    const int nfaces = 5;
    static int adjedges[][4] = {
        {2,3,0,1},{2,3,0,1},{2,3,0,1},{2,3,0,1},{2,3,0,1}
    };
    static int adjfaces[][4] = {
        {3, 1,-1,-1},
        {4, 2,-1, 0},
        {-1,-1,-1, 1},
        {-1, 4, 0,-1},
        {-1,-1, 1, 3}
    };

    const DataType dt = dt_uint16;
    const int nchan = 4;       // RGBA
    const int alphachan = 3;
    const int pixelSize = DataSize(dt) * nchan;
    typedef uint16_t T;
    T one = (T)OneValue(dt);

    Ptex::String error;
    PtexWriter* w = PtexWriter::open(path, mt_quad, dt, nchan, alphachan,
                                     nfaces, error);
    check(w != 0, "open quad source writer");
    if (!w) { std::cerr << error.c_str() << std::endl; return; }
    w->setBorderModes(m_black, m_periodic);
    w->setEdgeFilterMode(efm_tanvec);
    w->writeMeta("note", "quad source");
    const double dvals[] = { 1.5, 2.5, 3.5 };
    w->writeMeta("dvals", dvals, 3);

    for (int f = 0; f < nfaces; f++) {
        // face 2 is a subface: its subface flag must survive the reduction
        FaceInfo info(faceres[f], adjfaces[f], adjedges[f], f == 2);
        std::vector<std::byte> buff(faceres[f].size64() * pixelSize);
        if (f == nfaces-1) {
            // constant face: fill with a single value
            T* p = reinterpret_cast<T*>(buff.data());
            for (size_t i = 0; i < faceres[f].size64(); i++)
                for (int c = 0; c < nchan; c++)
                    p[i*nchan+c] = T((0.25f + 0.1f*c) * one);
        }
        else {
            fillQuadFace<T>(buff, faceres[f], nchan, one, f);
        }
        check(w->writeFace(f, info, buff.data()), "write quad source face");
    }

    check(w->close(error), "close quad source");
    if (!error.empty() && error[0]) std::cerr << error.c_str() << std::endl;
    w->release();
}

void testQuadProxy()
{
    const char* srcPath = "reduce_quad_src.ptx";
    const char* proxyPath = "reduce_quad_proxy.ptx";
    buildQuadSource(srcPath);

    const Res maxRes(8, 8);
    Ptex::String error;
    check(PtexWriter::reduce(srcPath, proxyPath, maxRes, error),
          "generate quad proxy");
    if (!error.empty() && error[0]) std::cerr << error.c_str() << std::endl;

    PtexPtr<PtexTexture> src(PtexTexture::open(srcPath, error));
    PtexPtr<PtexTexture> proxy(PtexTexture::open(proxyPath, error));
    check(src && proxy, "reopen quad textures");
    if (!src || !proxy) return;

    // guarantee the tiled read path (getData on a tiled face) is exercised
    {
        PtexPtr<PtexFaceData> face0(src->getData(0));
        check(face0 && face0->isTiled(), "large source face is stored tiled");
    }

    // header / metadata preservation
    check(proxy->meshType() == src->meshType(), "mesh type preserved");
    check(proxy->dataType() == src->dataType(), "data type preserved");
    check(proxy->numChannels() == src->numChannels(), "channel count preserved");
    check(proxy->alphaChannel() == src->alphaChannel(), "alpha channel preserved");
    check(proxy->numFaces() == src->numFaces(), "face count preserved");
    check(proxy->uBorderMode() == src->uBorderMode(), "u border mode preserved");
    check(proxy->vBorderMode() == src->vBorderMode(), "v border mode preserved");
    check(proxy->edgeFilterMode() == src->edgeFilterMode(), "edge filter mode preserved");
    check(proxy->hasMipMaps(), "proxy has regenerated mipmaps");

    PtexPtr<PtexMetaData> sm(src->getMetaData());
    PtexPtr<PtexMetaData> pm(proxy->getMetaData());
    check(sm->numKeys() == pm->numKeys(), "meta data entry count preserved");
    const char* note = 0;
    pm->getValue("note", note);
    check(note && strcmp(note, "quad source") == 0, "string meta data preserved");
    const double* dvals = 0;
    int dcount = 0;
    pm->getValue("dvals", dvals, dcount);
    check(dcount == 3 && dvals && dvals[1] == 2.5, "double meta data preserved");

    const DataType dt = src->dataType();
    const int nchan = src->numChannels();
    const int pixelSize = DataSize(dt) * nchan;

    // alpha convention: level-0 data is unmultiplied, but opening with
    // premultiply=true must return alpha-premultiplied texels
    {
        PtexPtr<PtexTexture> premul(PtexTexture::open(proxyPath, error, true));
        check(premul && premul->alphaChannel() == 3, "reopen proxy premultiplied");
        if (premul) {
            const FaceInfo& pinfo = premul->getFaceInfo(1);
            std::vector<std::byte> raw(pinfo.res.size64() * pixelSize);
            std::vector<std::byte> mul(pinfo.res.size64() * pixelSize);
            proxy->getData(1, raw.data(), 0);   // unmultiplied
            premul->getData(1, mul.data(), 0);  // premultiplied
            bool scaled = false;
            for (size_t i = 0; i < pinfo.res.size64(); i++) {
                float rawPx[8], mulPx[8];
                ConvertToFloat(rawPx, raw.data() + i*pixelSize, dt, nchan);
                ConvertToFloat(mulPx, mul.data() + i*pixelSize, dt, nchan);
                float a = rawPx[3];
                for (int c = 0; c < 3; c++) {
                    if (a < 0.999f && mulPx[c] <= rawPx[c] + 1e-4f) scaled = true;
                    float diff = mulPx[c] - rawPx[c]*a;
                    if (diff > 3.f/65535.f) {
                        check(false, "premultiplied texel equals color*alpha");
                    }
                }
            }
            check(scaled, "premultiplied data actually differs from raw");
        }
    }

    for (int f = 0; f < src->numFaces(); f++) {
        const FaceInfo& sinfo = src->getFaceInfo(f);
        const FaceInfo& pinfo = proxy->getFaceInfo(f);

        // resolution cap enforced
        check(pinfo.res.u() <= maxRes.u() && pinfo.res.v() <= maxRes.v(),
              "face within resolution limit");
        // adjacency preserved
        check(pinfo.adjedges == sinfo.adjedges, "adjacent edges preserved");
        for (int e = 0; e < 4; e++)
            check(pinfo.adjface(e) == sinfo.adjface(e), "adjacent face preserved");
        check(pinfo.isSubface() == sinfo.isSubface(), "subface flag preserved");
        check(pinfo.isConstant() == sinfo.isConstant(), "constant flag preserved");

        // expected clamped resolution
        Res expectedRes = sinfo.res;
        expectedRes.clamp(maxRes);
        check(pinfo.res == expectedRes, "face resolution matches clamped limit");

        if (sinfo.isConstant()) {
            check(memcmp(src->getConstantData(f), proxy->getConstantData(f),
                         pixelSize) == 0,
                  "constant face value preserved");
            continue;
        }

        // read source full-res and expected reduction, compare against proxy
        std::vector<std::byte> srcData(sinfo.res.size64() * pixelSize);
        src->getData(f, srcData.data(), 0);
        std::vector<std::byte> expected =
            expectedReduce(mt_quad, dt, nchan, srcData, sinfo.res, pinfo.res);

        std::vector<std::byte> proxyData(pinfo.res.size64() * pixelSize);
        proxy->getData(f, proxyData.data(), 0);
        check(facesMatch(expected, proxyData, dt, nchan),
              "reduced face data matches expected reduction");
    }
}

// Triangle mesh: symmetric reductions only.
void buildTriSource(const char* path)
{
    const int nfaces = 4;
    const DataType dt = dt_float;
    const int nchan = 3;
    const int alphachan = -1;
    const int pixelSize = DataSize(dt) * nchan;
    typedef float T;
    T one = (T)OneValue(dt);
    static const Res faceres[] = { Res(9,9), Res(7,7), Res(5,5), Res(3,3) };

    Ptex::String error;
    PtexWriter* w = PtexWriter::open(path, mt_triangle, dt, nchan, alphachan,
                                     nfaces, error);
    check(w != 0, "open tri source writer");
    if (!w) return;
    w->setBorderModes(m_clamp, m_clamp);
    for (int f = 0; f < nfaces; f++) {
        FaceInfo info(faceres[f]);
        info.setadjfaces((f+1)%nfaces, (f+2)%nfaces, -1, -1);
        std::vector<std::byte> buff(faceres[f].size64() * pixelSize);
        fillTriFace<T>(buff, faceres[f], nchan, one, f);
        check(w->writeFace(f, info, buff.data()), "write tri source face");
    }
    check(w->close(error), "close tri source");
    w->release();
}

void testTriProxy()
{
    const char* srcPath = "reduce_tri_src.ptx";
    const char* proxyPath = "reduce_tri_proxy.ptx";
    buildTriSource(srcPath);

    const Res maxRes(4, 4);
    Ptex::String error;
    check(PtexWriter::reduce(srcPath, proxyPath, maxRes, error),
          "generate tri proxy");

    PtexPtr<PtexTexture> src(PtexTexture::open(srcPath, error));
    PtexPtr<PtexTexture> proxy(PtexTexture::open(proxyPath, error));
    check(src && proxy, "reopen tri textures");
    if (!src || !proxy) return;

    check(proxy->meshType() == mt_triangle, "tri mesh type preserved");
    const DataType dt = src->dataType();
    const int nchan = src->numChannels();
    const int pixelSize = DataSize(dt) * nchan;

    for (int f = 0; f < src->numFaces(); f++) {
        const FaceInfo& sinfo = src->getFaceInfo(f);
        const FaceInfo& pinfo = proxy->getFaceInfo(f);
        check(pinfo.res.u() == pinfo.res.v(), "tri face stays symmetric");
        check(pinfo.res.u() <= maxRes.u(), "tri face within limit");
        check(pinfo.adjface(0) == sinfo.adjface(0) &&
              pinfo.adjface(1) == sinfo.adjface(1),
              "tri adjacency preserved");

        std::vector<std::byte> srcData(sinfo.res.size64() * pixelSize);
        src->getData(f, srcData.data(), 0);
        std::vector<std::byte> expected =
            expectedReduce(mt_triangle, dt, nchan, srcData, sinfo.res, pinfo.res);
        std::vector<std::byte> proxyData(pinfo.res.size64() * pixelSize);
        proxy->getData(f, proxyData.data(), 0);
        check(facesMatch(expected, proxyData, dt, nchan),
              "reduced tri face matches expected");
    }

    // the proxy must behave as an ordinary texture under filtering
    float result[3] = {0,0,0};
    PtexFilter::Options opts(PtexFilter::f_bilinear);
    PtexFilter::eval(proxy, opts, result, 0, nchan, 0, 0.5f, 0.5f,
                     0.1f, 0.0f, 0.0f, 0.1f);
    check(result[0] >= 0.f && result[0] <= 1.f, "proxy filters like a normal texture");

    // an asymmetric cap on a triangle mesh must apply the smaller limit to
    // both dimensions (triangles are always symmetric)
    Ptex::String error2;
    check(PtexWriter::reduce(srcPath, "reduce_tri_asym.ptx", Res(2, 4), error2),
          "asymmetric cap accepted for triangle mesh");
    PtexPtr<PtexTexture> asym(PtexTexture::open("reduce_tri_asym.ptx", error2));
    if (asym) {
        for (int f = 0; f < asym->numFaces(); f++) {
            const FaceInfo& info = asym->getFaceInfo(f);
            check(info.res.u() == info.res.v() && info.res.u() <= 4,
                  "tri face symmetric within smaller limit");
        }
    }
}

// A limit larger than every face must leave data and resolutions unchanged.
void testPassthrough()
{
    const char* srcPath = "reduce_quad_src.ptx";
    const char* proxyPath = "reduce_passthrough.ptx";
    Ptex::String error;
    check(PtexWriter::reduce(srcPath, proxyPath, Res(15, 15), error),
          "generate passthrough proxy");

    PtexPtr<PtexTexture> src(PtexTexture::open(srcPath, error));
    PtexPtr<PtexTexture> proxy(PtexTexture::open(proxyPath, error));
    check(src && proxy, "reopen passthrough textures");
    if (!src || !proxy) return;

    const DataType dt = src->dataType();
    const int nchan = src->numChannels();
    const int pixelSize = DataSize(dt) * nchan;
    for (int f = 0; f < src->numFaces(); f++) {
        const FaceInfo& sinfo = src->getFaceInfo(f);
        const FaceInfo& pinfo = proxy->getFaceInfo(f);
        check(pinfo.res == sinfo.res, "passthrough keeps original resolution");

        std::vector<std::byte> a(sinfo.res.size64() * pixelSize);
        std::vector<std::byte> b(pinfo.res.size64() * pixelSize);
        src->getData(f, a.data(), 0);
        proxy->getData(f, b.data(), 0);
        check(facesMatch(a, b, dt, nchan), "passthrough keeps original data");
    }
}

// Invalid limits must be rejected without producing a file.
void testInvalidLimit()
{
    const char* outPath = "reduce_invalid.ptx";
    remove(outPath);
    Ptex::String error;
    bool ok = PtexWriter::reduce("reduce_quad_src.ptx", outPath,
                                 Res(-1, 4), error);
    check(!ok, "negative u limit rejected");
    ok = PtexWriter::reduce("reduce_quad_src.ptx", outPath,
                            Res(4, -1), error);
    check(!ok, "negative v limit rejected");

    FILE* fp = fopen(outPath, "rb");
    check(fp == 0, "no output file written for invalid limit");
    if (fp) fclose(fp);
}

// A missing source texture must be reported as an error.
void testMissingInput()
{
    Ptex::String error;
    bool ok = PtexWriter::reduce("does_not_exist.ptx", "reduce_missing_out.ptx",
                                 Res(8, 8), error);
    check(!ok, "missing input texture rejected");
}

} // anonymous namespace

int main()
{
    testQuadProxy();
    testTriProxy();
    testPassthrough();
    testInvalidLimit();
    testMissingInput();

    if (g_failures) {
        std::cerr << "reducetest: " << g_failures << " failure(s)" << std::endl;
        return 1;
    }
    std::cout << "reducetest: all checks passed" << std::endl;
    return 0;
}
