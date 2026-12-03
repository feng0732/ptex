/*
  Test for caller-supplied mipmap reduction levels:
  PtexWriter::writeFaceReduction() and writeConstantFaceReduction().

  Verifies that:
   - caller-supplied reduction data is stored verbatim and can be read back
     by face and requested resolution;
   - supplied and auto-generated levels coexist (auto levels are reduced from
     the nearest available higher level, which may itself be supplied);
   - constant reductions round-trip;
   - invalid reduction requests are rejected;
   - levels can be supplied even when genmipmaps=false;
   - rewriting a face discards previously supplied reductions.
*/

#include <iostream>
#include <stdlib.h>
#include <stdio.h>
#include <cmath>
#include "Ptexture.h"

using namespace Ptex;

namespace {

const int nchan = 3;
const Ptex::DataType dt = Ptex::dt_float;

const int pixelSize = Ptex::DataSize(dt) * nchan;

void fillLevel0(int faceid, Ptex::Res res, float* data)
{
    int ures = res.u(), vres = res.v();
    for (int v = 0; v < vres; v++) {
        for (int u = 0; u < ures; u++) {
            float* px = data + (v * ures + u) * nchan;
            px[0] = float(faceid + 1) + float(u) / ures;
            px[1] = float(v) / vres;
            px[2] = 0.25f;
        }
    }
}

void fillMarker(float* data, int npixels, float marker)
{
    for (int i = 0; i < npixels; i++) {
        data[i * nchan + 0] = marker;
        data[i * nchan + 1] = marker + 0.01f;
        data[i * nchan + 2] = marker + 0.02f;
    }
}

bool pixelMatches(const float* px, float marker)
{
    return std::fabs(px[0] - marker) < 1e-6f &&
           std::fabs(px[1] - (marker + 0.01f)) < 1e-6f &&
           std::fabs(px[2] - (marker + 0.02f)) < 1e-6f;
}

// Verify every texel of a face/res readback equals the given marker pattern.
bool checkMarker(PtexTexture* tx, int faceid, Ptex::Res res, float marker, const char* what)
{
    int npixels = res.size64();
    float* buf = (float*)malloc(size_t(npixels) * pixelSize);
    tx->getData(faceid, buf, 0, res);
    bool ok = true;
    for (int i = 0; i < npixels; i++) {
        if (!pixelMatches(buf + i * nchan, marker)) { ok = false; break; }
    }
    free(buf);
    if (!ok) {
        std::cerr << "FAIL: " << what << " (face " << faceid << ", res "
                  << res.u() << "x" << res.v() << ") did not match expected data" << std::endl;
    }
    return ok;
}

// Verify that a face/res readback does NOT equal a marker (i.e. the library
// generated its own data rather than storing the marker).
bool checkNotMarker(PtexTexture* tx, int faceid, Ptex::Res res, float marker, const char* what)
{
    int npixels = res.size64();
    float* buf = (float*)malloc(size_t(npixels) * pixelSize);
    tx->getData(faceid, buf, 0, res);
    bool allMatch = true;
    for (int i = 0; i < npixels; i++) {
        if (!pixelMatches(buf + i * nchan, marker)) { allMatch = false; break; }
    }
    free(buf);
    if (allMatch) {
        std::cerr << "FAIL: " << what << " (face " << faceid << ", res "
                  << res.u() << "x" << res.v() << ") unexpectedly matched marker data" << std::endl;
        return false;
    }
    return true;
}

bool expectFailure(bool result, const char* what)
{
    if (result) {
        std::cerr << "FAIL: " << what << " should have returned false" << std::endl;
        return false;
    }
    return true;
}

} // namespace

int main(int /*argc*/, char** /*argv*/)
{
    // Two quad faces, both 8x8 (log2 3,3): auto levels are 4x4 (lvl1), 2x2 (lvl2)
    const int nfaces = 2;
    const Ptex::Res faceRes(3, 3);
    const int level0Pixels = faceRes.size64();
    int adjfaces[4] = { -1, -1, -1, -1 };
    int adjedges[4] = { 0, 1, 2, 3 };
    const Ptex::FaceInfo faceInfo(faceRes, adjfaces, adjedges);

    Ptex::String error;

    // ---------------------------------------------------------------
    // File 1: genmipmaps=true; face 0 uses custom levels, face 1 auto
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest1.ptx", Ptex::mt_quad, dt, nchan, -1, nfaces, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);

        // face 0: register the caller-supplied 4x4 (level1) before writing level 0;
        // the 2x2 (level2) is then auto-reduced from the custom 4x4
        Ptex::Res res4x4(2, 2);
        float* marker4x4 = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(marker4x4, res4x4.size64(), 11.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, marker4x4)) {
            std::cerr << "FAIL: writeFaceReduction(0, 4x4)" << std::endl; return 1;
        }
        free(marker4x4);

        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: writeFace(0)" << std::endl; return 1;
        }

        // face 1: level 0 only; all reductions auto-generated
        fillLevel0(1, faceRes, data);
        if (!w->writeFace(1, faceInfo, data)) {
            std::cerr << "FAIL: writeFace(1)" << std::endl; return 1;
        }
        free(data);

        if (!w->close(error)) { std::cerr << error.c_str() << std::endl; return 1; }
        w->release();

        PtexPtr<PtexTexture> tx(PtexTexture::open("mtest1.ptx", error));
        if (!tx) { std::cerr << error.c_str() << std::endl; return 1; }
        if (!tx->hasMipMaps()) { std::cerr << "FAIL: expected hasMipMaps()" << std::endl; return 1; }

        // custom 4x4 level must read back verbatim
        if (!checkMarker(tx, 0, Ptex::Res(2, 2), 11.0f, "custom 4x4 reduction")) return 1;
        // auto 2x2 level was reduced from the custom 4x4, so it must carry the marker pattern
        if (!checkMarker(tx, 0, Ptex::Res(1, 1), 11.0f, "auto 2x2 reduced from custom 4x4")) return 1;
        // level 0 must be untouched (not the marker)
        if (!checkNotMarker(tx, 0, Ptex::Res(3, 3), 11.0f, "level 0 of custom face")) return 1;
        // face 1 levels are library-generated, never the marker
        if (!checkNotMarker(tx, 1, Ptex::Res(2, 2), 11.0f, "auto face 4x4")) return 1;
        if (!checkNotMarker(tx, 1, Ptex::Res(1, 1), 11.0f, "auto face 2x2")) return 1;
    }

    // ---------------------------------------------------------------
    // File 2: constant reduction level
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest2.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);

        // constant 2x2 level (level 2), registered before the level-0 face
        float constPx[nchan] = { 22.0f, 22.01f, 22.02f };
        if (!w->writeConstantFaceReduction(0, faceInfo, Ptex::Res(1, 1), constPx)) {
            std::cerr << "FAIL: writeConstantFaceReduction" << std::endl; return 1;
        }

        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: writeFace" << std::endl; return 1;
        }
        free(data);
        if (!w->close(error)) { std::cerr << error.c_str() << std::endl; return 1; }
        w->release();

        PtexPtr<PtexTexture> tx(PtexTexture::open("mtest2.ptx", error));
        if (!tx) { std::cerr << error.c_str() << std::endl; return 1; }
        // all 4 texels of the constant 2x2 level must equal the stored value
        if (!checkMarker(tx, 0, Ptex::Res(1, 1), 22.0f, "constant 2x2 reduction")) return 1;
        // the 1x1 request dynamically reduces the constant 2x2 and stays constant
        float buf[nchan];
        tx->getData(0, buf, 0, Ptex::Res(0, 0));
        if (!pixelMatches(buf, 22.0f)) {
            std::cerr << "FAIL: 1x1 readback of constant reduction chain" << std::endl;
            return 1;
        }
    }

    // ---------------------------------------------------------------
    // File 3: genmipmaps=false, custom levels still stored/readable
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest3.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error,
                             /*genmipmaps=*/false);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);

        // supply only a single 4x4 level before writeFace; no auto chain is generated
        Ptex::Res res4x4(2, 2);
        float* marker4x4 = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(marker4x4, res4x4.size64(), 33.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, marker4x4)) {
            std::cerr << "FAIL: writeFaceReduction with genmipmaps=false" << std::endl; return 1;
        }
        free(marker4x4);

        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: writeFace" << std::endl; return 1;
        }
        free(data);

        if (!w->close(error)) { std::cerr << error.c_str() << std::endl; return 1; }
        w->release();

        PtexPtr<PtexTexture> tx(PtexTexture::open("mtest3.ptx", error));
        if (!tx) { std::cerr << error.c_str() << std::endl; return 1; }
        if (!tx->hasMipMaps()) { std::cerr << "FAIL: custom level should make hasMipMaps() true" << std::endl; return 1; }
        if (!checkMarker(tx, 0, Ptex::Res(2, 2), 33.0f, "custom level with genmipmaps=false")) return 1;
    }

    // ---------------------------------------------------------------
    // File 4: invalid reduction requests are rejected
    // Each bad call gets a fresh writer: an argument error poisons the
    // writer (consistent with the rest of the PtexWriter error model).
    // ---------------------------------------------------------------
    {
        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);
        fillLevel0(0, faceRes, data);

        // run one invalid call on a fresh writer; expected result is false
        struct BadCase { int faceid; Ptex::FaceInfo info; Ptex::Res res; const char* what; };
        // a 1x1-texel face cannot be reduced below one pixel
        Ptex::FaceInfo oneTexelInfo(Ptex::Res(0, 0), adjfaces, adjedges);
        BadCase cases[] = {
            { 0, faceInfo, Ptex::Res(3, 3), "reduction equal to face resolution" },
            { 0, faceInfo, Ptex::Res(2, 3), "anisotropic reduction" },
            { 0, faceInfo, Ptex::Res(4, 4), "enlarging reduction" },
            { 99, faceInfo, Ptex::Res(2, 2), "out-of-range faceid" },
            { 0, oneTexelInfo, Ptex::Res(-1, -1), "reduction below one pixel" },
        };
        bool ok = true;
        for (const BadCase& c : cases) {
            PtexWriter* bw =
                PtexWriter::open("mtest4.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
            if (!bw) { std::cerr << error.c_str() << std::endl; return 1; }
            // release() reports the poisoned-writer error on stderr; silence it
            FILE* saved = stderr;
            stderr = fopen("/dev/null", "w");
            bool rejected = !bw->writeFaceReduction(c.faceid, c.info, c.res, data);
            bw->release();
            fclose(stderr);
            stderr = saved;
            ok &= expectFailure(!rejected, c.what);
        }

        // a valid writer with a proper registration still works end to end
        PtexWriter* w =
            PtexWriter::open("mtest4.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }
        if (!w->writeFaceReduction(0, faceInfo, Ptex::Res(2, 2), data)) {
            std::cerr << "FAIL: valid writeFaceReduction" << std::endl; return 1;
        }
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: writeFace" << std::endl; return 1;
        }
        free(data);
        if (!ok) return 1;
        if (!w->close(error)) { std::cerr << error.c_str() << std::endl; return 1; }
        w->release();
    }

    // ---------------------------------------------------------------
    // File 5: reductions registered after writeFace are rejected at close
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest5.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);
        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: writeFace" << std::endl; return 1;
        }
        // too late: the level-0 face was already processed
        Ptex::Res res4x4(2, 2);
        float* marker4x4 = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(marker4x4, res4x4.size64(), 44.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, marker4x4)) {
            std::cerr << "FAIL: late writeFaceReduction registration" << std::endl; return 1;
        }
        free(marker4x4);
        free(data);

        if (w->close(error)) {
            std::cerr << "FAIL: close() should reject reductions registered after writeFace()"
                      << std::endl;
            return 1;
        }
        w->release();
    }

    // ---------------------------------------------------------------
    // File 6: reductions without any level-0 face are rejected at close
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest6.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        Ptex::Res res4x4(2, 2);
        float* marker4x4 = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(marker4x4, res4x4.size64(), 55.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, marker4x4)) {
            std::cerr << "FAIL: writeFaceReduction" << std::endl; return 1;
        }
        free(marker4x4);

        if (w->close(error)) {
            std::cerr << "FAIL: close() should reject reductions without level-0 data"
                      << std::endl;
            return 1;
        }
        w->release();
    }

    // ---------------------------------------------------------------
    // File 7: rewriting a face discards old reductions; new ones registered
    // before the rewrite take effect
    // ---------------------------------------------------------------
    {
        PtexWriter* w =
            PtexWriter::open("mtest7.ptx", Ptex::mt_quad, dt, nchan, -1, 1, error);
        if (!w) { std::cerr << error.c_str() << std::endl; return 1; }

        float* data = (float*)malloc(size_t(level0Pixels) * pixelSize);

        // first version of the face with one custom reduction
        Ptex::Res res4x4(2, 2);
        float* oldMarker = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(oldMarker, res4x4.size64(), 44.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, oldMarker)) {
            std::cerr << "FAIL: first writeFaceReduction" << std::endl; return 1;
        }
        free(oldMarker);
        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: first writeFace" << std::endl; return 1;
        }

        // rewrite: register a replacement reduction before the new writeFace
        float* newMarker = (float*)malloc(size_t(res4x4.size64()) * pixelSize);
        fillMarker(newMarker, res4x4.size64(), 66.0f);
        if (!w->writeFaceReduction(0, faceInfo, res4x4, newMarker)) {
            std::cerr << "FAIL: replacement writeFaceReduction" << std::endl; return 1;
        }
        free(newMarker);
        fillLevel0(0, faceRes, data);
        if (!w->writeFace(0, faceInfo, data)) {
            std::cerr << "FAIL: rewrite writeFace" << std::endl; return 1;
        }
        free(data);

        if (!w->close(error)) { std::cerr << error.c_str() << std::endl; return 1; }
        w->release();

        PtexPtr<PtexTexture> tx(PtexTexture::open("mtest7.ptx", error));
        if (!tx) { std::cerr << error.c_str() << std::endl; return 1; }
        // the new custom reduction is stored, the old one is gone
        if (!checkMarker(tx, 0, Ptex::Res(2, 2), 66.0f,
                         "replacement reduction after face rewrite")) return 1;
        if (!checkNotMarker(tx, 0, Ptex::Res(2, 2), 44.0f,
                            "stale reduction after face rewrite")) return 1;
    }

    std::cout << "mtest: all custom mipmap reduction tests passed" << std::endl;
    return 0;
}
