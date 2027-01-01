// Six doubles worked on together: five voices and a spare lane. SSE2, which every x64 processor
// has; plain arrays elsewhere. The functions are those of Parts.h, lane by lane.
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "Parts.h"
#if defined (__SSE2__) || defined (_M_X64)
 #include <emmintrin.h>
 #define P5_SSE2 1
#endif

namespace p5 {

constexpr int kLanes = 6;

#if P5_SSE2

struct Vec
{
    __m128d p[3];
    Vec() = default;
    Vec (double x) { p[0] = p[1] = p[2] = _mm_set1_pd (x); }
    static Vec load (const double* x)  { Vec r; for (int i = 0; i < 3; ++i) r.p[i] = _mm_loadu_pd (x + 2 * i); return r; }
    void store (double* x) const       { for (int i = 0; i < 3; ++i) _mm_storeu_pd (x + 2 * i, p[i]); }
};
#define P5_LANES(name, op) inline Vec name (const Vec& a, const Vec& b) { Vec r; r.p[0] = op (a.p[0], b.p[0]); r.p[1] = op (a.p[1], b.p[1]); r.p[2] = op (a.p[2], b.p[2]); return r; }
P5_LANES (operator+, _mm_add_pd)
P5_LANES (operator-, _mm_sub_pd)
P5_LANES (operator*, _mm_mul_pd)
P5_LANES (operator/, _mm_div_pd)
P5_LANES (vmin, _mm_min_pd)
P5_LANES (vmax, _mm_max_pd)
P5_LANES (operator<, _mm_cmplt_pd) // all bits set where true
P5_LANES (operator&, _mm_and_pd)
#undef P5_LANES
inline Vec select (const Vec& mask, const Vec& a, const Vec& b) { Vec r; for (int i = 0; i < 3; ++i) r.p[i] = _mm_or_pd (_mm_and_pd (mask.p[i], a.p[i]), _mm_andnot_pd (mask.p[i], b.p[i])); return r; }
inline bool any (const Vec& m) { return _mm_movemask_pd (_mm_or_pd (_mm_or_pd (m.p[0], m.p[1]), m.p[2])) != 0; }
inline Vec vsqrt (const Vec& a) { Vec r; for (int i = 0; i < 3; ++i) r.p[i] = _mm_sqrt_pd (a.p[i]); return r; }
inline Vec vabs (const Vec& a)  { Vec r; const auto s = _mm_set1_pd (-0.0); for (int i = 0; i < 3; ++i) r.p[i] = _mm_andnot_pd (s, a.p[i]); return r; }

inline Vec vexp (const Vec& in)
{
    Vec out;
    for (int i = 0; i < 3; ++i)
    {
        const auto x = _mm_min_pd (_mm_max_pd (in.p[i], _mm_set1_pd (-700.0)), _mm_set1_pd (700.0));
        const auto y = _mm_mul_pd (x, _mm_set1_pd (184.6649652337873));
        const auto k = _mm_cvtpd_epi32 (y);
        const auto r = _mm_mul_pd (_mm_sub_pd (y, _mm_cvtepi32_pd (k)), _mm_set1_pd (0.005415212348514945));
        const auto one = _mm_set1_pd (1.0);
        const auto p = _mm_add_pd (one, _mm_mul_pd (r, _mm_add_pd (one, _mm_mul_pd (r, _mm_add_pd (_mm_set1_pd (0.5), _mm_mul_pd (r, _mm_set1_pd (1.0 / 6)))))));
        const auto n = _mm_and_si128 (k, _mm_set1_epi32 (127));
        const auto t = _mm_loadh_pd (_mm_load_sd (mathTables.exp2 + _mm_cvtsi128_si32 (n)), mathTables.exp2 + _mm_cvtsi128_si32 (_mm_srli_si128 (n, 4)));
        const auto e = _mm_unpacklo_epi32 (_mm_setzero_si128(), _mm_slli_epi32 (_mm_srai_epi32 (k, 7), 20));
        out.p[i] = _mm_mul_pd (_mm_castsi128_pd (_mm_add_epi64 (_mm_castpd_si128 (t), e)), p);
    }
    return out;
}
inline Vec vlog (const Vec& in) // positive, normal
{
    Vec out;
    for (int i = 0; i < 3; ++i)
    {
        const auto b = _mm_castpd_si128 (in.p[i]);
        const auto m = _mm_castsi128_pd (_mm_or_si128 (_mm_and_si128 (b, _mm_set1_epi64x (0xfffffffffffffll)), _mm_set1_epi64x (0x3ff0000000000000ll)));
        const auto n = _mm_and_si128 (_mm_srli_epi64 (b, 44), _mm_set1_epi64x (255));
        const int i0 = _mm_cvtsi128_si32 (n), i1 = _mm_cvtsi128_si32 (_mm_srli_si128 (n, 8));
        const auto inv = _mm_loadh_pd (_mm_load_sd (mathTables.inv + i0), mathTables.inv + i1), lg = _mm_loadh_pd (_mm_load_sd (mathTables.lg + i0), mathTables.lg + i1);
        const auto one = _mm_set1_pd (1.0);
        const auto r = _mm_sub_pd (_mm_mul_pd (m, inv), one);
        const auto e = _mm_sub_pd (_mm_cvtepi32_pd (_mm_shuffle_epi32 (_mm_srli_epi64 (b, 52), _MM_SHUFFLE (3, 1, 2, 0))), _mm_set1_pd (1023.0));
        const auto q = _mm_mul_pd (r, _mm_sub_pd (one, _mm_mul_pd (r, _mm_sub_pd (_mm_set1_pd (0.5), _mm_mul_pd (r, _mm_set1_pd (1.0 / 3))))));
        out.p[i] = _mm_add_pd (_mm_add_pd (_mm_mul_pd (e, _mm_set1_pd (0.6931471805599453)), lg), q);
    }
    return out;
}

#else

struct Vec
{
    double p[kLanes];
    Vec() = default;
    Vec (double x) { for (double& v : p) v = x; }
    static Vec load (const double* x) { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = x[i]; return r; }
    void store (double* x) const      { for (int i = 0; i < kLanes; ++i) x[i] = p[i]; }
};
#define P5_LANES(name, expr) inline Vec name (const Vec& a, const Vec& b) { Vec r; for (int i = 0; i < kLanes; ++i) { const double x = a.p[i], y = b.p[i]; r.p[i] = expr; } return r; }
P5_LANES (operator+, x + y)
P5_LANES (operator-, x - y)
P5_LANES (operator*, x * y)
P5_LANES (operator/, x / y)
P5_LANES (vmin, std::min (x, y))
P5_LANES (vmax, std::max (x, y))
P5_LANES (operator<, x < y ? 1.0 : 0.0)
P5_LANES (operator&, x * y)
#undef P5_LANES
inline Vec select (const Vec& m, const Vec& a, const Vec& b) { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = m.p[i] > 0 ? a.p[i] : b.p[i]; return r; }
inline bool any (const Vec& m) { for (double v : m.p) if (v > 0) return true; return false; }
inline Vec vsqrt (const Vec& a) { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = std::sqrt (a.p[i]); return r; }
inline Vec vabs (const Vec& a)  { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = std::fabs (a.p[i]); return r; }
inline Vec vexp (const Vec& a)  { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = fastExp (a.p[i]); return r; }
inline Vec vlog (const Vec& a)  { Vec r; for (int i = 0; i < kLanes; ++i) r.p[i] = fastLog (a.p[i]); return r; }

#endif

inline Vec vtanh (const Vec& x) { return Vec (1.0) - Vec (2.0) / (vexp (x + x) + Vec (1.0)); }

// Sum of products of floats, for the decimator.
inline float dot (const float* a, const float* b, size_t n)
{
    size_t i = 0;
    float sum = 0;
   #if P5_SSE2
    __m128 s0 = _mm_setzero_ps(), s1 = s0, s2 = s0, s3 = s0;
    for (; i + 16 <= n; i += 16)
    {
        s0 = _mm_add_ps (s0, _mm_mul_ps (_mm_loadu_ps (a + i), _mm_loadu_ps (b + i)));
        s1 = _mm_add_ps (s1, _mm_mul_ps (_mm_loadu_ps (a + i + 4), _mm_loadu_ps (b + i + 4)));
        s2 = _mm_add_ps (s2, _mm_mul_ps (_mm_loadu_ps (a + i + 8), _mm_loadu_ps (b + i + 8)));
        s3 = _mm_add_ps (s3, _mm_mul_ps (_mm_loadu_ps (a + i + 12), _mm_loadu_ps (b + i + 12)));
    }
    alignas (16) float q[4];
    _mm_store_ps (q, _mm_add_ps (_mm_add_ps (s0, s1), _mm_add_ps (s2, s3)));
    sum = q[0] + q[1] + q[2] + q[3];
   #endif
    for (; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

} // namespace p5
