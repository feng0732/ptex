// Verification test for tanvec cross-face filtering of constant / low-res faces.
//
// Two quad faces share an edge that is face 0's right edge (eid=1) and
// face 1's bottom edge (eid=0), so a kernel crossing that edge is rotated
// by rot = eid - aeid + 2 = 1 - 0 + 2 = 3 (ccw steps):
//
//   +-------+
//   |       |
//   | face 1 |
//   |       |
//   +-------+------+
//   |       |      |   shared edge: face0 right (1) / face1 bottom (0)
//   | face 0       |
//   |       |      |
//   +-------+------+
//
// A 2-channel tangent-vector texture (efm_tanvec) is written and face 0 is
// sampled near its right edge with a wide kernel.  Tangent vectors
// contributed by face 1 are stored in face 1's own parameter direction and
// must be rotated into face 0's parameter direction regardless of how
// face 1 is stored:
//
//   A) REP_CONST:  uniform face (f.isConstant() applyConst branch)
//   B) REP_NORMAL: 4x4 non-uniform face sampled at full res (normal
//      k.apply() pixel path - the reference behavior, already correct)
//   C) REP_REDUCED: 128x128 tiled face with constant tiles, so the kernel
//      hits the dh->isConstant() applyConst branch (uniform tile encoding)
//
// A plain color texture (efm_none) with identical data must be unaffected
// by the fix (all representations agree in both modes).

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "Ptexture.h"

using namespace Ptex;

namespace {

const int nfaces = 2;
const int nchan = 2;

// edge ids: 0=bottom 1=right 2=top 3=left
int adjfaces[2][4] = {
    /*0*/ { -1, 1, -1, -1 },
    /*1*/ { 0, -1, -1, -1 },
};
int adjedges[2][4] = {
    /*0*/ { 0, 0, 0, 0 },
    /*1*/ { 1, 0, 0, 0 },
};

enum Rep { REP_CONST, REP_NORMAL, REP_REDUCED };

// Physical tangent vector stored by face 1 in its own parameter space.
const float V1_U = 0.0f;
const float V1_V = 1.0f;

void writeTexture(const char* path, Rep rep, bool tanvec, bool face0Zero)
{
    String error;
    PtexWriter* w = PtexWriter::open(path, mt_quad, dt_float, nchan,
                                    /*alphachan*/ -1, nfaces, error);
    if (!w) { fprintf(stderr, "open failed: %s\n", error.c_str()); exit(1); }
    w->setBorderModes(m_clamp, m_clamp);
    if (tanvec) w->setEdgeFilterMode(efm_tanvec);

    for (int fid = 0; fid < nfaces; fid++) {
        int log2;
        if (fid == 0) log2 = 3;                                  // 8x8
        else if (rep == REP_NORMAL) log2 = 2;                   // 4x4
        else if (rep == REP_REDUCED) log2 = 7;                  // 128x128, tiled
        else log2 = 3;                                          // 8x8 constant
        Res res(log2, log2);
        FaceInfo fi(res, adjfaces[fid], adjedges[fid]);
        int nu = res.u(), nv = res.v();
        std::vector<float> data(nu*nv*nchan);

        if (fid == 0) {
            if (face0Zero) {
                // all zero: isolates the contribution that crosses from face 1
                for (int i = 0; i < nu*nv*nchan; i++) data[i] = 0.0f;
            } else {
                // non-uniform so the neighborhood can never be flagged constant
                for (int v = 0; v < nv; v++)
                    for (int u = 0; u < nu; u++) {
                        float* p = &data[(v*nu+u)*nchan];
                        p[0] = 1.0f;
                        p[1] = 0.01f * (float)u / (float)(nu-1);
                    }
            }
        }
        else if (rep == REP_REDUCED) {
            // uniform 128x128 face: large enough to be stored as tiles,
            // and every tile is encoded as a constant block, so the
            // filter's dh->isConstant() applyConst branch is exercised
            for (int i = 0; i < nu*nv; i++) {
                data[i*nchan+0] = V1_U;
                data[i*nchan+1] = V1_V;
            }
        }
        else if (rep == REP_NORMAL) {
            // non-uniform 4x4 (so it is stored and sampled as real texels),
            // with only a tiny perturbation around (V1_U, V1_V)
            for (int v = 0; v < nv; v++)
                for (int u = 0; u < nu; u++) {
                    float* p = &data[(v*nu+u)*nchan];
                    p[0] = V1_U + 0.001f * (float)((u + v) & 1);
                    p[1] = V1_V;
                }
        }
        else {
            // uniform (V1_U, V1_V): written as a constant face
            for (int i = 0; i < nu*nv; i++) {
                data[i*nchan+0] = V1_U;
                data[i*nchan+1] = V1_V;
            }
        }

        if (!w->writeFace(fid, fi, data.data())) {
            fprintf(stderr, "writeFace %d failed\n", fid); exit(1);
        }
    }
    if (!w->close(error)) { fprintf(stderr, "close failed: %s\n", error.c_str()); exit(1); }
    w->release();
}

void evalAt(const char* path, float u, float v, float width, float out[2])
{
    String error;
    PtexPtr<PtexCache> c(PtexCache::create(0, 1024*1024));
    PtexPtr<PtexTexture> r(c->get(path, error));
    if (!r) { fprintf(stderr, "get failed: %s\n", error.c_str()); exit(1); }

    PtexFilter::Options opts(PtexFilter::f_box, 0, 1.0);
    PtexPtr<PtexFilter> f(PtexFilter::getFilter(r, opts));
    float result[2] = {0, 0};
    f->eval(result, 0, nchan, /*faceid*/ 0, u, v, width, 0, 0, width);
    out[0] = result[0]; out[1] = result[1];
}

bool close(float a, float b, float tol) { return std::fabs(a-b) < tol; }

int runCase(const char* label, bool tanvec)
{
    const char* paths[3] = {
        "work/data/tv_const.ptx",
        "work/data/tv_normal.ptx",
        "work/data/tv_reduced.ptx",
    };
    writeTexture(paths[0], REP_CONST, tanvec, /*face0Zero=*/false);
    writeTexture(paths[1], REP_NORMAL, tanvec, /*face0Zero=*/false);
    writeTexture(paths[2], REP_REDUCED, tanvec, /*face0Zero=*/false);

    // sample near the right edge of face 0; the wide kernel crosses the
    // shared edge into face 1.  v stays at the middle to avoid corners.
    float u = 0.97f, v = 0.5f, width = 0.25f;
    float rc[2], rn[2], rr[2];
    evalAt(paths[0], u, v, width, rc);
    evalAt(paths[1], u, v, width, rn);
    evalAt(paths[2], u, v, width, rr);

    printf("[%s] const=(% .6f,% .6f) normal=(% .6f,% .6f) reduced=(% .6f,% .6f)\n",
           label, rc[0], rc[1], rn[0], rn[1], rr[0], rr[1]);

    // const and reduced hold the exact same physical value; the normal
    // representation only differs by its 0.001 texel perturbation.
    int failures = 0;
    if (!close(rc[0], rr[0], 1e-5f) || !close(rc[1], rr[1], 1e-5f)) {
        printf("  FAIL: constant-face and reduced-mip results differ\n");
        failures++;
    }
    if (!close(rc[0], rn[0], 1e-2f) || !close(rc[1], rn[1], 1e-2f)) {
        printf("  FAIL: constant-face result differs from normal pixel path\n");
        failures++;
    }
    if (!close(rr[0], rn[0], 1e-2f) || !close(rr[1], rn[1], 1e-2f)) {
        printf("  FAIL: reduced-mip result differs from normal pixel path\n");
        failures++;
    }

    if (tanvec) {
        // analytic check: with face 0 set to zero, the result is purely the
        // portion of the kernel that crossed into face 1.  Face 1 stores
        // (V1_U,V1_V)=(0,1) in its own parameter space; after the rot=3
        // rotation into face 0's frame it must read (1,0), scaled only by
        // the crossing kernel weight.  A missing rotation would leave (0,1).
        const char* zpaths[3] = {
            "work/data/tv_zero_const.ptx",
            "work/data/tv_zero_normal.ptx",
            "work/data/tv_zero_reduced.ptx",
        };
        writeTexture(zpaths[0], REP_CONST, true, /*face0Zero=*/true);
        writeTexture(zpaths[1], REP_NORMAL, true, /*face0Zero=*/true);
        writeTexture(zpaths[2], REP_REDUCED, true, /*face0Zero=*/true);
        for (int i = 0; i < 3; i++) {
            float r[2];
            evalAt(zpaths[i], u, v, width, r);
            float mag = std::sqrt(r[0]*r[0] + r[1]*r[1]);
            printf("  [%s] pure cross-face vector=(% .6f,% .6f) mag=%.6f\n",
                   i == 0 ? "const  " : i == 1 ? "normal " : "reduced",
                   r[0], r[1], mag);
            if (!(mag > 1e-4f)) { printf("  FAIL: no cross-face contribution detected\n"); failures++; continue; }
            // direction of (1,0): u component must dominate and be positive
            if (!(r[0] > 0.99f*mag && std::fabs(r[1]) < 0.01f*mag)) {
                printf("  FAIL: cross-face vector not rotated into current face direction "
                       "(expected ~(+mag,0))\n");
                failures++;
            }
        }
    }

    if (failures == 0) printf("  PASS: all storage representations share direction semantics\n");
    return failures;
}

} // namespace

int main()
{
    int failures = 0;
    failures += runCase("tanvec", /*tanvec=*/true);
    failures += runCase("color ", /*tanvec=*/false);
    if (failures) { printf("\n%d check(s) FAILED\n", failures); return 1; }
    printf("\nAll checks passed\n");
    return 0;
}
