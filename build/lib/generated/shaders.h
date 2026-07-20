#ifndef _GENERATED_SHADERS_H_
#define _GENERATED_SHADERS_H_

// Auto-generated from lib/shaders/*.{vert,frag}.
// The GLSL version line is injected by CMake based on platform:
//   macOS  → #version 330 core
//   Win/Linux → #version 300 es
// The .frag/.vert files themselves contain no #version directive.

namespace EdgeLighting
{
        namespace ShaderSource
        {
                static const char *const WIREFRAME_VERT_SRC = R"shadersrc(#version 330 core
precision highp float;

layout(location = 0) in vec2 aPos;

uniform mat4 uMVP;

void main() {
    gl_Position = uMVP * vec4(aPos, 0.0, 1.0);
}

)shadersrc";

                static const char *const WIREFRAME_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

uniform vec4 uColor;

out vec4 fragColor;

void main() {
    fragColor = uColor;
}

)shadersrc";

                static const char *const NEON_VERT_SRC = R"shadersrc(#version 330 core
precision highp float;

layout(location = 0) in vec2 aPos;

out vec2 vPos;

uniform mat4 uMVP;

void main() {
    vPos = aPos;
    gl_Position = uMVP * vec4(aPos, 0.0, 1.0);
}

)shadersrc";

                static const char *const NEON_FRAG_SRC = R"shadersrc(#version 330 core
#ifndef _EDGE_LIGHTING_NEON_TUNING_H_
#define _EDGE_LIGHTING_NEON_TUNING_H_

// ---------------------------------------------------------------------------
// Shared neon tuning constants — single source of truth.
//
// Consumed by BOTH:
//   - the single-pass neon shaders (neon.frag, neon-optimized.frag), where
//     CMake text-injects this file via @NEON_TUNING@ in shaders.h.in, and
//   - the C++ renderers (neon-renderer.cpp, neon-optimized-renderer.cpp),
//     which #include it for the early-out quad-sizing factors.
//
// Why macros and not const/constexpr: GLSL ES 3.00 has no constexpr and
// rejects the 'f' float-literal suffix, so a `const float X = 0.9f;` cannot
// be written once and stay valid in both languages. Plain #define is the only
// form that compiles identically as GLSL and as C++ from a single file.
// (For C++-only constants, prefer constexpr — macros are used here strictly
// because these values must also live inside the shaders.)
//
// ASCII only: keep this file free of non-ASCII so every GLSL compiler accepts
// the injected text.
// ---------------------------------------------------------------------------

// clang-format off
// --- Filament (the sharp bright line) ---
#define FILAMENT_MIN_HALF_WIDTH   0.5
#define FILAMENT_GAIN             12.0

// --- Halo (sharp coloured glow). Kernel uses g * sqrt(g) ~ p = 1.5. The sum
//     is normalised by kg^2 to recover unit-density brightness. ---
#define HALO_GAIN                 0.90
#define HALO_NORM_FACTOR          0.43
#define HALO_SPACING_FLOOR        1.2

// --- Bloom (wide background spill) ---
#define BLOOM_REACH_TO_GLOW       6.0
#define BLOOM_SPACING_FLOOR       4.0
#define BLOOM_NORM_FACTOR         0.32

// --- Grading ---
#define TONE_MAP_SHOULDER         0.6
#define GAMMA_EXPONENT            0.85

// --- Epsilons ---
#define SIDE_SOFT_EPSILON         1e-5
#define WSUM_EPSILON              1e-6

// --- Far early-out (CPU-side quad sizing). The draw quad is sized to
//     rect + max(glowRadius * RADIUS_FACTOR, sampleSpacing * SPACING_FACTOR),
//     which must stay >= a few * the bloom reach so the quad never clips
//     visible glow. Used only by the renderers' setupGeometry now (the
//     shaders no longer discard). ---
#define EARLY_OUT_RADIUS_FACTOR   48.0
#define EARLY_OUT_SPACING_FACTOR  32.0

#endif // _EDGE_LIGHTING_NEON_TUNING_H_

precision highp float;

// ---------------------------------------------------------------------------
// Tuning constants
// ---------------------------------------------------------------------------

#define GLOW_SIDE_BOTH    0
#define GLOW_SIDE_INSIDE  1
#define GLOW_SIDE_OUTSIDE 2

// All other tuning constants (FILAMENT_*, HALO_*, BLOOM_*, grading, epsilons)
// are injected from lib/include/renderer/neon-tuning.h via @NEON_TUNING@ in
// shaders.h.in — single source of truth shared with the C++ renderer.
//
// (Far early-out lives on the CPU: the draw quad is sized to rect + earlyOut,
//  so there's no per-fragment discard here. See neon-renderer.cpp.)

// ---------------------------------------------------------------------------
// Uniforms
// ---------------------------------------------------------------------------

in vec2 vPos;
out vec4 fragColor;

uniform vec2  uRectSize;
uniform float uCornerRadius;
uniform float uLineWidth;
uniform float uFilamentFalloff; ///< Generalized-Gaussian exponent (N = value * 2); 1.0 = pure Gaussian, lower = smoother (Laplace-like), higher = flatter top.
uniform float uIntensity;
uniform float uTime;
uniform float uHueRotationRate;
uniform float uGlowRadius;
uniform float uBloomStrength;
uniform int   uGlowSide;
uniform float uGlowSideSoftness;

uniform float uSampleSpacing;

// Loop sample positions (perimeter points) as an N×1 RGBA8 data texture,
// texelFetch'd in the gather loop. Using a texture instead of a
// `uniform vec2 uLoopSamples[N]` array avoids the large per-element uniform
// allocation, which can blow the fragment uniform-vector limit (and silently
// fail to link) on some mobile GLES drivers.
//
// RGBA8 is the only guaranteed byte texture: each position is packed as two
// 16-bit fixed-point coords (x = R:hi G:lo, y = B:hi A:lo), normalised to
// [0,1] over [-uSampleMaxCoord, uSampleMaxCoord] and decoded below.
uniform sampler2D uLoopSamplesTex;
uniform float     uSampleMaxCoord;

// Travelling segment — Gaussian brightness peak at uSegmentPosition along
// the perimeter. When uSegmentBoost == 0 the feature is effectively inactive
// (headW is uniformly 1, just a few wasted ops per sample).
uniform float uSegmentPosition;
uniform float uSegmentLength;
uniform float uSegmentBoost;

// Arc gating — only samples whose perimeter position falls within an arc of
// uArcLength starting at uArcStart contribute. Defaults (0, 1) = full lit.
//   uArcLength = 0 → nothing lit
//   uArcLength = 1 → fully lit, regardless of start (start is just a phase)
uniform float uArcStart;
uniform float uArcLength;

// 1-row 2D LUT (REPEAT-wrapped) holding the precomputed colour ring.
// Replaces the in-shader sampleStops loop + HSV blend on the hot path.
// GLES 3.0 does not support sampler1D, so we use a 1-row 2D texture.
uniform sampler2D uGradientLUT;

// Distance (in pixels, from the rect edge) to the draw quad's edge. The whole
// emission is faded to zero just before this, so the bloom never shows a hard
// rectangular cutoff where the quad clips it — independent of bloom strength.
uniform float uQuadMargin;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Decode a byte-packed loop sample. Per coord: hi(channel) + lo(channel)/255
// reconstructs the 16-bit value in [0,1]; (2*n - 1) maps it to [-1,1];
// * uSampleMaxCoord scales back to pixels in [-uSampleMaxCoord, uSampleMaxCoord].
// The /255 keeps the intermediate < 1 so it stays fp16-safe.
vec2 decodeSample(vec4 e) {
    vec2 n = vec2(e.r + e.g * (1.0 / 255.0), e.b + e.a * (1.0 / 255.0));
    return (2.0 * n - 1.0) * uSampleMaxCoord;
}

float sdRoundBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

// Returns 1.0 if sample at perimeter position @c si is inside an arc that
// starts at @p start and extends forwards by @p length. Length 0 = empty,
// length 1 = full (start becomes an irrelevant phase). Anything in between
// is a wrap-aware [start, start+length] range over the unit circle.
// Fractional [0, 1] contribution of the sample at @p si to the lit arc.
// Two design points:
//   1. Smooth feather (~1 sample-width) at each end via smoothstep, so a
//      sample crossing a boundary ramps up/down instead of snapping on/off.
//   2. Wrap-aware via testing both @p si and @p si + 1 and taking the max.
//      When the arc extends past 1.0 (end > 1.0), a sample near position 0
//      is physically close to end via the perimeter loop; the virtual
//      @p si + 1 test picks that up. Same expression handles the non-wrap
//      case because @p si + 1 always falls outside a sub-unit arc there.
//
// Both together fix the "sample-density gap" — without them, when the arc's
// head sweeps across the wrap point between the last and first samples,
// there's no sample position to represent the head for ~1/N of the
// perimeter, so the arc visually stalls. With smooth + wrap check, sample 0
// starts contributing before sample N-1 stops.
float arcInside(float si, float start, float length, float invNumSamples) {
    if (length >= 1.0 - 1e-6) return 1.0;   // full coverage
    if (length <= 1e-6)       return 0.0;   // empty
    // Feather = ½ sample width OUTSIDE the arc on each side. Placement
    // OUTSIDE ensures the sample sitting exactly at `start` or `end` gets
    // weight 1.0 — visible ends line up with debug markers. The ½-sample
    // span reduces bleed on long arcs (length ≈ 1) where the small dark gap
    // would otherwise glow from the feather overlapping the boundary sample.
    // invNumSamples comes from the loop-sample texture width so the feather
    // automatically matches the number of gather points.
    float f   = 0.5 * invNumSamples;
    float end = start + length;
    float g1a = smoothstep(start - f, start, si);
    float g2a = 1.0 - smoothstep(end, end + f, si);
    float g1b = smoothstep(start - f, start, si + 1.0);
    float g2b = 1.0 - smoothstep(end, end + f, si + 1.0);
    return max(g1a * g2a, g1b * g2b);
}

// ---------------------------------------------------------------------------

void main() {
    vec2  halfSize = uRectSize * 0.5;
    float d  = sdRoundBox(vPos, halfSize, uCornerRadius);
    float ad = abs(d);

    // Note: the far-exterior early-out is handled on the CPU — the draw quad is
    // sized to rect + earlyOut in NeonRenderer::setupGeometry, so geometry culls
    // the far region instead of a per-fragment discard (tiler-friendly).
    // The one-sided cuts below stay as discards: they cull a useful half-band
    // the quad can't express.
    float softEdge = max(uGlowSideSoftness, SIDE_SOFT_EPSILON);
    if (uGlowSide == GLOW_SIDE_INSIDE  && d >  softEdge) discard;
    if (uGlowSide == GLOW_SIDE_OUTSIDE && d < -softEdge) discard;

    // --- Filament -----------------------------------------------------
    // Generalized-Gaussian profile with exponentially smooth falloff:
    //
    //   core(ad) = exp(-ln(2) * (ad / sigma)^N)
    //
    // sigma = half-brightness radius (core = 0.5 at ad = sigma).
    // N = 2 * uFilamentFalloff controls the shape:
    //   uFilamentFalloff = 0.5 → N = 1   (Laplace — heavy tails, smooth peak)
    //   uFilamentFalloff = 1.0 → N = 2   (Gaussian — pure smooth falloff; default)
    //   uFilamentFalloff = 2.0 → N = 4   (platykurtic — flatter top, sharper shoulder)
    //   uFilamentFalloff = 5.0 → N = 10  (near-rectangular)
    //
    // The Gaussian has no power-law tail (unlike the old super-Lorentzian),
    // so the filament reads as a clean thin line with a naturally smooth
    // roll-off — no heavy glow bleed far from the line axis.
    //
    // Peak at ad = 0 is always exactly 1.0.
    //
    // lineGate fades the filament from 0 at lineWidth = 0 up to full at
    // lineWidth = FILAMENT_MIN_HALF_WIDTH * 2, so lineWidth = 0 means "no
    // line" instead of a single-pixel bright dot.
    float halfWidth = uLineWidth * 0.5;
    float sigma     = max(halfWidth, 0.5);
    float N         = 2.0 * max(uFilamentFalloff, 1e-3);
    float core      = exp2(-pow(ad / sigma, N));
    float lineGate  = clamp(uLineWidth / (FILAMENT_MIN_HALF_WIDTH * 2.0), 0.0, 1.0);

    // --- Kernel widths ------------------------------------------------
    // Halo kernel doubles as the colour-gather weight (saves a divide per
    // sample with no visible difference vs. the previous 1.5×-wider weight).
    // The width is floored to haloFloor so the gather never beads into dots,
    // even at tiny glow radii. That floor must NOT manufacture a halo when the
    // user asked for none (glowRadius == 0): haloGate (below) fades the halo's
    // intensity from 0 at glowRadius=0 up to full once glowRadius reaches the
    // floor, so glowRadius=0 reads as "filament only".
    float haloFloor = uSampleSpacing * HALO_SPACING_FLOOR;
    float kg  = max(uGlowRadius,                       haloFloor);
    float kg2 = kg * kg;
    float bw  = max(uGlowRadius * BLOOM_REACH_TO_GLOW, uSampleSpacing * BLOOM_SPACING_FLOOR);
    float bw2 = bw * bw;

    // --- Additive gather --------------------------------------------------
    // Per iteration: 1 texture fetch + decode for the sample position, 1 sub,
    // 1 dot, 2 reciprocals, 1 sqrt, 1 gradient-LUT lookup, 1 exp() + a couple
    // of mul/adds for the travelling-segment head weight (unconditional — when
    // uSegmentBoost == 0 the bell becomes headW = 1 so it's a no-op result,
    // but the exp still runs). No pow(), no in-shader stops walk, no HSV math.
    // Sweep advance is folded into the GL_REPEAT-wrapped LUT — no fract() either.
    float glow      = 0.0;
    float bloom     = 0.0;
    vec3  acc       = vec3(0.0);
    float wsum      = 0.0;
    float wsumArc   = 0.0; // ∑ lit g — for the sharp filament gate
    float headWSum  = 0.0; // ∑ headW(i) · g(i)  — for the position-weighted average

    // Read the sample count from the loop-sample texture itself — no hardcoded
    // #define needed. The C++ side controls it when rebuilding the texture.
    int numSamples = textureSize(uLoopSamplesTex, 0).x;
    float invNumSamples = 1.0 / float(max(numSamples, 1));

    // Negate the time term so a positive hueRotationRate scrolls the colours
    // WITH the winding (sample index i advances in the winding direction; the
    // REPEAT-wrapped LUT handles the resulting negative coordinate).
    float ti   = -uTime * uHueRotationRate;
    float dti  = invNumSamples;
    float invSegSigma = 1.0 / max(uSegmentLength * 0.5, 1e-3);
    float si   = 0.0; // sample's normalised perimeter position

    for (int i = 0; i < numSamples; i++) {
        vec2  dv  = vPos - decodeSample(texelFetch(uLoopSamplesTex, ivec2(i, 0), 0));
        float dd  = dot(dv, dv);

        float g   = 1.0 / (dd + kg2);
        // Arc gating: arcW is 0 (off) or 1 (on). lg = "lit g".
        float arcW = arcInside(si, uArcStart, uArcLength, invNumSamples);
        float lg   = g * arcW;

        glow  += lg * sqrt(g);              // -> ~1/D^2 neon halo, arc-gated
        bloom += arcW / (dd + bw2);         // -> ~1/D   wide spill, arc-gated

        acc  += texture(uGradientLUT, vec2(ti, 0.5)).rgb * lg;
        // wsum accumulates ALL samples (not arc-gated). This way `col` and
        // `headWAvg` divide by the full local sample density — fragments far
        // from the lit arc get a denominator that grows even as `acc` and
        // `headWSum` stay near zero, so the SDF-derived filament naturally
        // fades to black instead of showing the lit colour everywhere.
        // wsumArc is the arc-gated counterpart — used to compute a sharper
        // litFraction below for hard-cutting the filament past the arc edge.
        wsum    += g;
        wsumArc += lg;

        // --- Travelling-segment head weight (Gaussian, wrap-around) -------
        // Only lit samples contribute to the bell average so the segment
        // boost can't "shine through" into the off-arc region.
        float segDist = abs(si - uSegmentPosition);
        segDist = min(segDist, 1.0 - segDist);
        float bell = exp(-(segDist * invSegSigma) * (segDist * invSegSigma));
        float headW = 1.0 + uSegmentBoost * bell;
        headWSum += headW * lg;

        ti  += dti;
        si  += dti;
    }
    glow  *= uSampleSpacing * kg2 * HALO_NORM_FACTOR;
    bloom *= uSampleSpacing * bw  * BLOOM_NORM_FACTOR;

    vec3 col = acc / max(wsum, WSUM_EPSILON);
    // Position-weighted average head-multiplier for this fragment.
    // When uSegmentBoost == 0 every headW is 1 → headWAvg == 1 → no-op.
    float headWAvg = headWSum / max(wsum, WSUM_EPSILON);

    // Sharp gate for the SDF-derived filament. `col` already softly fades at
    // the arc boundary (acc/wsum dilution), but with FILAMENT_GAIN at 12 even
    // a 50%-lit boundary still produces a visible line. litFraction is the
    // ratio of lit-to-total sample weight; smoothstepped above 0.5 it cleanly
    // suppresses the filament past the arc end without affecting halo/bloom.
    float litFraction = wsumArc / max(wsum, WSUM_EPSILON);
    float filamentGate = smoothstep(0.5, 1.0, litFraction);

    // Halo visibility follows glowRadius so glowRadius == 0 means "filament
    // only". Below the anti-bead floor the kernel can't shrink further, so we
    // dim instead — fading the halo to nothing at glowRadius=0.
    float haloGate = clamp(uGlowRadius / max(haloFloor, 1e-4), 0.0, 1.0);

    vec3 result  = col * core  * FILAMENT_GAIN  * uIntensity * headWAvg * filamentGate * lineGate;
    result      += col * glow  * HALO_GAIN      * uIntensity * headWAvg * haloGate;
    result      += col * bloom * uBloomStrength * uIntensity * headWAvg;

    // --- One-sided cut: mask the WHOLE emission at the line ----------
    if (uGlowSide == GLOW_SIDE_INSIDE)       result *= smoothstep( softEdge, -softEdge, d);
    else if (uGlowSide == GLOW_SIDE_OUTSIDE) result *= smoothstep(-softEdge,  softEdge, d);

    // --- Quad-edge fade: the draw quad ends at d == uQuadMargin (exterior).
    // Fade the emission to zero over the last stretch so a strong bloom never
    // shows a hard rectangular cutoff where the quad clips it. Interior pixels
    // have d < 0, well below the fade band, so they're unaffected.
    result *= 1.0 - smoothstep(uQuadMargin * 0.8, uQuadMargin, d);

    // --- Grade --------------------------------------------------------
    result = result / (result + vec3(TONE_MAP_SHOULDER));
    result = pow(result, vec3(GAMMA_EXPONENT));

    // Premultiplied-alpha output so the effect composites over arbitrary
    // background objects instead of only adding light. Coverage = brightest
    // channel: the hot filament core (alpha ~ 1) occludes the background and
    // reads as a solid tube; the dim halo/bloom (alpha ~ 0) stay additive; the
    // dark surround (alpha = 0) leaves the background untouched. Pairs with
    // glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA) in the renderer.
    float alpha = clamp(max(result.r, max(result.g, result.b)), 0.0, 1.0);
    fragColor = vec4(result, alpha);
}

)shadersrc";

                static const char *const NEON_GRADIENT_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

in vec2 vPos;
out vec4 fragColor;

uniform vec2  uRectSize;
uniform float uCornerRadius;
uniform float uTime;
uniform float uHueRotationRate;
uniform float uLineWidth;

uniform int   uColorStopCount;
uniform float uColorStopPositions[16];
uniform vec4  uColorStopColors[16];
uniform int   uBlendSpace;

// Debug: when true, write the gradient colour at every pixel (no perimeter mask)
// so the entire FBO is filled. Pairs with uShowGradient in the glow shader.
uniform bool  uFullGradient;

// ---------------------------------------------------------------------------
// Tuning constants — Pass 1 only writes within a thin band along the perimeter.
// ---------------------------------------------------------------------------

// Minimum bar half-width in pixels (keeps thin lines from collapsing).
#define BAR_MIN_HALF_WIDTH    2.0
// Extra pixels of margin around the bar where the alpha mask falls off.
#define BAR_FADE_MARGIN       2.0
// Below this mask value the fragment is invisible — skip.
#define MASK_DISCARD_EPSILON  0.01

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

vec3 rgb2hsv(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10;
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (d + e), q.x);
}

vec3 blendRGB(vec3 a, vec3 b, float t) { return mix(a, b, t); }

vec3 blendHSV(vec3 a, vec3 b, float t) {
    vec3 ha = rgb2hsv(a);
    vec3 hb = rgb2hsv(b);
    float dh = hb.x - ha.x;
    if (dh > 0.5)  dh -= 1.0;
    if (dh < -0.5) dh += 1.0;
    return hsv2rgb(vec3(ha.x + dh * t, mix(ha.y, hb.y, t), mix(ha.z, hb.z, t)));
}

vec3 blend(vec3 a, vec3 b, float t) {
    return (uBlendSpace == 1) ? blendHSV(a, b, t) : blendRGB(a, b, t);
}

vec3 sampleStops(float pos) {
    int count = uColorStopCount;
    if (count <= 0) return vec3(1.0);
    if (count == 1) return uColorStopColors[0].rgb;
    if (count == 2) {
        float tri = 1.0 - abs(2.0 * pos - 1.0);
        return blend(uColorStopColors[0].rgb, uColorStopColors[1].rgb, tri);
    }
    for (int i = 0; i < count; i++) {
        int next = (i + 1 < count) ? i + 1 : 0;
        float a = uColorStopPositions[i];
        float b = uColorStopPositions[next];
        if (next != 0) {
            if (pos >= a && pos < b) {
                float t = (pos - a) / max(b - a, 0.0001);
                return blend(uColorStopColors[i].rgb, uColorStopColors[next].rgb, t);
            }
        } else {
            float wrapLen = (1.0 - a) + b;
            if (pos >= a) {
                float t = (pos - a) / max(wrapLen, 0.0001);
                return blend(uColorStopColors[i].rgb, uColorStopColors[next].rgb, t);
            }
            if (pos < b) {
                float t = ((1.0 - a) + pos) / max(wrapLen, 0.0001);
                return blend(uColorStopColors[i].rgb, uColorStopColors[next].rgb, t);
            }
        }
    }
    return uColorStopColors[0].rgb;
}

float sdRoundBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

// Map any point to a [0,1] perimeter position along the rounded rectangle edge.
float getPerimPosCCW(vec2 p, vec2 halfSize, float r) {
    vec2 c = halfSize - r;
    vec2 ap = abs(p);
    vec2 sp = sign(p);
    vec2 cp;

    if (ap.x > c.x && ap.y > c.y) {
        vec2 delta = ap - c;
        float d = length(delta);
        vec2 dir = delta / d;
        cp = vec2(c.x + dir.x * r, c.y + dir.y * r) * sp;
    } else if (ap.x > c.x) {
        cp = vec2(halfSize.x, clamp(ap.y, 0.0, c.y)) * sp;
    } else if (ap.y > c.y) {
        cp = vec2(clamp(ap.x, 0.0, c.x), halfSize.y) * sp;
    } else {
        float ex = c.x - ap.x;
        float ey = c.y - ap.y;
        if (ex < ey)
            cp = vec2(halfSize.x, ap.y) * sp;
        else
            cp = vec2(ap.x, halfSize.y) * sp;
    }

    float w = 2.0 * c.x;
    float h = 2.0 * c.y;
    float arc = 0.5 * 3.1415926535 * r;
    float total = 4.0 * arc + 2.0 * w + 2.0 * h;

    if (abs(cp.x + halfSize.x) < 0.001) {
        float t = (c.y - cp.y) / h;
        return (t * h) / total;
    }
    if (abs(cp.y + halfSize.y) < 0.001) {
        float t = (cp.x + c.x) / w;
        return (h + arc + t * w) / total;
    }
    if (abs(cp.x - halfSize.x) < 0.001) {
        float t = (cp.y + c.y) / h;
        return (h + arc + w + arc + t * h) / total;
    }
    if (abs(cp.y - halfSize.y) < 0.001) {
        float t = (c.x - cp.x) / w;
        return (h + arc + w + arc + h + arc + t * w) / total;
    }

    if (cp.x < 0.0 && cp.y < 0.0) {
        float a = atan(-cp.y - c.y, -cp.x - c.x);
        float t = (a + 3.14159265) / (3.14159265 * 0.5);
        return (t * arc) / total;
    }
    if (cp.x > 0.0 && cp.y < 0.0) {
        float a = atan(-cp.y - c.y, cp.x - c.x);
        float t = (a + 3.14159265 * 0.5) / (3.14159265 * 0.5);
        return (h + arc + w + t * arc) / total;
    }
    if (cp.x > 0.0 && cp.y > 0.0) {
        float a = atan(cp.y - c.y, cp.x - c.x);
        float t = a / (3.14159265 * 0.5);
        return (h + arc + w + arc + h + t * arc) / total;
    }
    float a = atan(cp.y - c.y, cp.x + c.x);
    float t = (a - 3.14159265 * 0.5) / (3.14159265 * 0.5);
    return (h + arc + w + arc + h + arc + w + t * arc) / total;
}

// Closest point on the rounded-rect perimeter to p.
float closestPerimDist(vec2 p, vec2 halfSize, float r, out vec2 cp) {
    vec2 c = halfSize - r;
    vec2 ap = abs(p);
    vec2 sp = sign(p);

    if (ap.x > c.x && ap.y > c.y) {
        vec2 delta = ap - c;
        float d = length(delta);
        vec2 dir = delta / d;
        cp = vec2(c.x + dir.x * r, c.y + dir.y * r) * sp;
    } else if (ap.x > c.x) {
        cp = vec2(halfSize.x, clamp(ap.y, 0.0, c.y)) * sp;
    } else if (ap.y > c.y) {
        cp = vec2(clamp(ap.x, 0.0, c.x), halfSize.y) * sp;
    } else {
        float ex = c.x - ap.x;
        float ey = c.y - ap.y;
        if (ex < ey)
            cp = vec2(halfSize.x, ap.y) * sp;
        else
            cp = vec2(ap.x, halfSize.y) * sp;
    }
    return length(p - cp);
}

void main() {
    vec2 halfSize = uRectSize * 0.5;

    // --- Debug: fill the FBO everywhere with a true conic gradient ---
    // Uses the angle from centre instead of closest-perimeter-point so the
    // visual is a smooth colour wheel, not 4 Voronoi regions.
    if (uFullGradient) {
        float angle = atan(vPos.y, vPos.x);
        float h     = fract(angle / (2.0 * 3.14159265) + 0.5 + uTime * uHueRotationRate);
        fragColor = vec4(sampleStops(h), 1.0);
        return;
    }

    // --- Normal mode: write only within a thin band around the perimeter ---
    float perimPos = getPerimPosCCW(vPos, halfSize, uCornerRadius);
    float h        = fract(perimPos + uTime * uHueRotationRate);
    vec3  col      = sampleStops(h);
    vec2  cp;
    float dist     = closestPerimDist(vPos, halfSize, uCornerRadius, cp);
    float sd       = sdRoundBox(vPos, halfSize, uCornerRadius);
    float lineHalf = max(uLineWidth * 0.5, BAR_MIN_HALF_WIDTH);

    if (sd > lineHalf + BAR_FADE_MARGIN) {
        fragColor = vec4(0.0);
        return;
    }

    float mask = 1.0 - smoothstep(0.0, lineHalf, dist);
    if (mask < MASK_DISCARD_EPSILON) {
        fragColor = vec4(0.0);
        return;
    }

    // Output PREMULTIPLIED so the subsequent blur averages colour weighted by
    // coverage. Without this, blurring would bleed full-strength colour into
    // nominally transparent pixels at the bar edge.
    fragColor = vec4(col * mask, mask);
}

)shadersrc";

                static const char *const NEON_BLUR_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

in vec2 vPos;
out vec4 fragColor;

uniform sampler2D uSource;       // bar (Pass 2) or H-blurred (Pass 3)
uniform vec2      uTexelSize;    // 1.0 / fboSize
uniform vec2      uDirection;    // (1,0) for horizontal, (0,1) for vertical
uniform float     uBlurRadius;   // requested blur extent in pixels (= glowRadius)

// ---------------------------------------------------------------------------
// 13-tap separable Gaussian. Kernel naturally has σ = 3 tap-units; the
// per-tap offset is scaled by uBlurRadius so the screen-space sigma in pixels
// equals uBlurRadius. Very large radii get a non-ideal kernel shape but the
// neon halo is forgiving — visually it stays smooth and crease-free.
// ---------------------------------------------------------------------------

#define BLUR_NATURAL_SIGMA 3.0
#define BLUR_TAPS_PER_SIDE 6

void main() {
    vec2 uv = gl_FragCoord.xy * uTexelSize;

    // Centre tap + 6 paired side taps; Gaussian weights for σ=3.
    const float w0 = 0.137;
    const float w[BLUR_TAPS_PER_SIDE] = float[BLUR_TAPS_PER_SIDE](
        0.1296, 0.1097, 0.0831, 0.0563, 0.0342, 0.0185
    );

    float stride = max(uBlurRadius, 1.0) / BLUR_NATURAL_SIGMA;
    vec2  step   = uDirection * uTexelSize * stride;

    vec3 result = texture(uSource, uv).rgb * w0;
    for (int i = 0; i < BLUR_TAPS_PER_SIDE; i++) {
        vec2 offset = step * float(i + 1);
        result += texture(uSource, uv + offset).rgb * w[i];
        result += texture(uSource, uv - offset).rgb * w[i];
    }

    fragColor = vec4(result, 1.0);
}

)shadersrc";

                static const char *const NEON_GLOW_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

in vec2 vPos;
out vec4 fragColor;

uniform vec2      uRectSize;
uniform float     uCornerRadius;
uniform float     uLineWidth;
uniform float     uIntensity;
uniform float     uTime;
uniform float     uGlowRadius;
uniform float     uBloomStrength;
uniform int       uGlowSide;          // 0 both, 1 inside, 2 outside
uniform float     uGlowSideSoftness;

uniform vec2      uViewportSize;
uniform sampler2D uBar;               // Pass 1 output (premultiplied bar)
uniform sampler2D uHalo;              // Pass 3 output (Gaussian-blurred bar)

uniform bool      uShowGradient;      // debug: bypass composite, show bar texture
uniform bool      uShowBlurred;       // debug: bypass composite, show blurred halo

// ---------------------------------------------------------------------------
// Tuning constants
// ---------------------------------------------------------------------------

#define GLOW_SIDE_BOTH    0
#define GLOW_SIDE_INSIDE  1
#define GLOW_SIDE_OUTSIDE 2

// -- Filament (bar boost) --
// The bar texture already has the right colour; FILAMENT_GAIN drives the
// sharp line to white-hot through the tone map.
#define FILAMENT_GAIN     12.0

// -- Halo (blurred bar) --
// Blurring spreads colour outward. Diluted by the kernel, so a high gain
// brings it back up to a usable brightness.
#define HALO_GAIN         3.0

// -- Early-out: blur kernel only extends ~2σ; past that, halo is dust.
#define EARLY_OUT_RADIUS  6.0

// -- Grading --
#define TONE_MAP_SHOULDER 0.6
#define GAMMA_EXPONENT    0.85
#define FILM_GRAIN_AMOUNT 0.04

// -- Epsilons --
#define SIDE_SOFT_EPSILON 1e-5

// ---------------------------------------------------------------------------

float sdRoundBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec2 uv   = gl_FragCoord.xy / uViewportSize;
    vec3 bar  = texture(uBar,  uv).rgb;  // premultiplied colour
    vec3 halo = texture(uHalo, uv).rgb;

    // --- Debug visualisations ---
    if (uShowGradient) { fragColor = vec4(bar,  1.0); return; }
    if (uShowBlurred)  { fragColor = vec4(halo, 1.0); return; }

    vec2  halfSize = uRectSize * 0.5;
    float d  = sdRoundBox(vPos, halfSize, uCornerRadius);
    float ad = abs(d);

    // --- Early-out: well past the blur reach there's nothing left to draw ---
    float earlyOut = uGlowRadius * EARLY_OUT_RADIUS;
    if (ad > earlyOut) discard;

    // Stronger early-out for one-sided modes: opposite half is dark anyway.
    float softEdge = max(uGlowSideSoftness, SIDE_SOFT_EPSILON);
    if (uGlowSide == GLOW_SIDE_INSIDE  && d >  softEdge) discard;
    if (uGlowSide == GLOW_SIDE_OUTSIDE && d < -softEdge) discard;

    // --- Composite: sharp filament + smooth halo + extra bloom -------------
    // The bar texture has the bright pixel-accurate line; multiplying it by
    // FILAMENT_GAIN drives the centre to white through the tone map. The blur
    // chain provides a crease-free halo because every screen pixel pulls
    // colour from a Gaussian-weighted neighbourhood of the bar — there's no
    // discontinuity at the corner diagonals (no closest-point projection).
    vec3 result = bar  * FILAMENT_GAIN                  * uIntensity
                + halo * (HALO_GAIN + uBloomStrength)   * uIntensity;

    // --- One-sided cut: mask the WHOLE emission at d = 0 -------------------
    if (uGlowSide == GLOW_SIDE_INSIDE)       result *= smoothstep( softEdge, -softEdge, d);
    else if (uGlowSide == GLOW_SIDE_OUTSIDE) result *= smoothstep(-softEdge,  softEdge, d);

    // --- Grade -------------------------------------------------------------
    result = result / (result + vec3(TONE_MAP_SHOULDER));
    result = pow(result, vec3(GAMMA_EXPONENT));
    result += (hash(gl_FragCoord.xy + uTime) - 0.5) * FILM_GRAIN_AMOUNT;

    // Premultiplied-alpha output (coverage = brightest channel) so the composite
    // blends over background objects: core occludes, halo/bloom add, surround is
    // transparent. Pairs with glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA).
    float alpha = clamp(max(result.r, max(result.g, result.b)), 0.0, 1.0);
    fragColor = vec4(result, alpha);
}

)shadersrc";

                static const char *const NEON_OPTIMIZED_FRAG_SRC = R"shadersrc(#version 330 core
#ifndef _EDGE_LIGHTING_NEON_TUNING_H_
#define _EDGE_LIGHTING_NEON_TUNING_H_

// ---------------------------------------------------------------------------
// Shared neon tuning constants — single source of truth.
//
// Consumed by BOTH:
//   - the single-pass neon shaders (neon.frag, neon-optimized.frag), where
//     CMake text-injects this file via @NEON_TUNING@ in shaders.h.in, and
//   - the C++ renderers (neon-renderer.cpp, neon-optimized-renderer.cpp),
//     which #include it for the early-out quad-sizing factors.
//
// Why macros and not const/constexpr: GLSL ES 3.00 has no constexpr and
// rejects the 'f' float-literal suffix, so a `const float X = 0.9f;` cannot
// be written once and stay valid in both languages. Plain #define is the only
// form that compiles identically as GLSL and as C++ from a single file.
// (For C++-only constants, prefer constexpr — macros are used here strictly
// because these values must also live inside the shaders.)
//
// ASCII only: keep this file free of non-ASCII so every GLSL compiler accepts
// the injected text.
// ---------------------------------------------------------------------------

// clang-format off
// --- Filament (the sharp bright line) ---
#define FILAMENT_MIN_HALF_WIDTH   0.5
#define FILAMENT_GAIN             12.0

// --- Halo (sharp coloured glow). Kernel uses g * sqrt(g) ~ p = 1.5. The sum
//     is normalised by kg^2 to recover unit-density brightness. ---
#define HALO_GAIN                 0.90
#define HALO_NORM_FACTOR          0.43
#define HALO_SPACING_FLOOR        1.2

// --- Bloom (wide background spill) ---
#define BLOOM_REACH_TO_GLOW       6.0
#define BLOOM_SPACING_FLOOR       4.0
#define BLOOM_NORM_FACTOR         0.32

// --- Grading ---
#define TONE_MAP_SHOULDER         0.6
#define GAMMA_EXPONENT            0.85

// --- Epsilons ---
#define SIDE_SOFT_EPSILON         1e-5
#define WSUM_EPSILON              1e-6

// --- Far early-out (CPU-side quad sizing). The draw quad is sized to
//     rect + max(glowRadius * RADIUS_FACTOR, sampleSpacing * SPACING_FACTOR),
//     which must stay >= a few * the bloom reach so the quad never clips
//     visible glow. Used only by the renderers' setupGeometry now (the
//     shaders no longer discard). ---
#define EARLY_OUT_RADIUS_FACTOR   48.0
#define EARLY_OUT_SPACING_FACTOR  32.0

#endif // _EDGE_LIGHTING_NEON_TUNING_H_

precision highp float;

// Precision: highp (NOT mediump). This renderer's "optimized" wins come from
// the half-res FBO, reduced gather sample count, data-texture sample lookup
// and the baked colour LUT — NOT from mediump. On desktop GLES (ANGLE on
// Windows) mediump maps to fp16, whose 65504 max and ~11-bit mantissa can't
// hold the fragment coordinates: the draw quad extends hundreds of px past
// the rect, so the interpolated vPos and dot(dv, dv) overflow/quantise and
// the gather divides go 0/0 = NaN, rasterising as scattered colour "noise
// dots". highp is mandatory for fragment shaders in GLES 3.0 (#version 300
// es), so this is safe on every 3.0 target; the mediump ALU savings weren't
// worth the precision breakage.

// ---------------------------------------------------------------------------
// Tuning constants
// ---------------------------------------------------------------------------

#define GLOW_SIDE_BOTH    0
#define GLOW_SIDE_INSIDE  1
#define GLOW_SIDE_OUTSIDE 2

// All other tuning constants (FILAMENT_*, HALO_*, BLOOM_*, grading, epsilons)
// are injected from lib/include/renderer/neon-tuning.h via @NEON_TUNING@ in
// shaders.h.in — single source of truth shared with the C++ renderer.
//
// (Far early-out lives on the CPU: the Pass-1 quad is sized to rect + earlyOut,
//  so there's no per-fragment discard here. See neon-optimized-renderer.cpp.)

// ---------------------------------------------------------------------------
// Uniforms
// ---------------------------------------------------------------------------

in vec2 vPos;
out vec4 fragColor;

uniform vec2  uRectSize;
uniform float uCornerRadius;
uniform float uLineWidth;
uniform float uFilamentFalloff; ///< Generalized-Gaussian exponent (N = value * 2); 1.0 = pure Gaussian, lower = smoother (Laplace-like), higher = flatter top.
uniform float uIntensity;
uniform float uTime;
uniform float uHueRotationRate;
uniform float uGlowRadius;
uniform float uBloomStrength;
uniform int   uGlowSide;
uniform float uGlowSideSoftness;

uniform float uSampleSpacing;

// Distance (in scaled/FBO px, from the rect edge) to the draw quad's edge.
// The emission is faded to zero just before this so a tight quad never shows
// a hard rectangular cutoff where a strong bloom is clipped.
uniform float uQuadMargin;

// Loop sample positions (perimeter points) as an N×1 data texture, texelFetch'd
// in the gather loop instead of a `uniform vec2[]` array (some mobile GLES
// drivers don't accept large uniform arrays / blow the uniform-vector limit).
// RGBA8 (only byte textures are guaranteed): each position is packed as two
// 16-bit fixed-point coords (x = R:hi G:lo, y = B:hi A:lo) over
// [-uSampleMaxCoord, uSampleMaxCoord]; decodeSample() reconstructs it.
uniform sampler2D uLoopSamplesTex;
uniform float     uSampleMaxCoord;

// Travelling segment — Gaussian brightness peak at uSegmentPosition along
// the perimeter. When uSegmentBoost == 0 the feature is effectively inactive
// (headW is uniformly 1, just a few wasted ops per sample).
uniform float uSegmentPosition;
uniform float uSegmentLength;
uniform float uSegmentBoost;

// Arc gating — only samples whose perimeter position falls within an arc of
// uArcLength starting at uArcStart contribute. Defaults (0, 1) = full lit.
//   uArcLength = 0 → nothing lit
//   uArcLength = 1 → fully lit, regardless of start (start is just a phase)
uniform float uArcStart;
uniform float uArcLength;

// 1-row 2D LUT (REPEAT-wrapped) holding the precomputed colour ring.
// Replaces the in-shader sampleStops loop + HSV blend on the hot path.
// GLES 3.0 does not support sampler1D, so we use a 1-row 2D texture.
uniform sampler2D uGradientLUT;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Decode a byte-packed loop sample. Per coord: hi + lo/255 reconstructs the
// 16-bit value in [0,1]; (2*n - 1) maps it to [-1,1]; * uSampleMaxCoord scales
// back to pixels in [-uSampleMaxCoord, uSampleMaxCoord]. The /255 keeps the
// intermediate < 1 so it stays fp16-safe in this mediump shader.
vec2 decodeSample(vec4 e) {
    vec2 n = vec2(e.r + e.g * (1.0 / 255.0), e.b + e.a * (1.0 / 255.0));
    return (2.0 * n - 1.0) * uSampleMaxCoord;
}

float sdRoundBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

// Returns 1.0 if sample at perimeter position @c si is inside an arc that
// starts at @p start and extends forwards by @p length. Length 0 = empty,
// length 1 = full (start becomes an irrelevant phase). Anything in between
// is a wrap-aware [start, start+length] range over the unit circle.
// See neon.frag for full rationale: feather sits OUTSIDE the arc's
// mathematical bounds so a sample exactly at start / end gets weight 1.
// The virtual si+1 check keeps the arc continuous across the wrap point.
float arcInside(float si, float start, float length, float invNumSamples) {
    if (length >= 1.0 - 1e-6) return 1.0;
    if (length <= 1e-6)       return 0.0;
    float f   = 0.5 * invNumSamples;
    float end = start + length;
    float g1a = smoothstep(start - f, start, si);
    float g2a = 1.0 - smoothstep(end, end + f, si);
    float g1b = smoothstep(start - f, start, si + 1.0);
    float g2b = 1.0 - smoothstep(end, end + f, si + 1.0);
    return max(g1a * g2a, g1b * g2b);
}

// ---------------------------------------------------------------------------

void main() {
    vec2  halfSize = uRectSize * 0.5;
    float d  = sdRoundBox(vPos, halfSize, uCornerRadius);
    float ad = abs(d);

    // Note: the far-exterior early-out (ad > earlyOut → discard) that the
    // standard NeonRenderer uses is intentionally absent here. The Pass-1
    // quad is sized on the CPU to exactly rect + earlyOut, so geometry culls
    // the far region instead — friendlier to tile-based mobile GPUs, which
    // pay a hidden-surface-removal penalty for any discard in the shader.
    //
    // The one-sided cuts below stay as discards: they cull a useful half of
    // the band (real work saved) and the quad can't express that shape.
    float softEdge = max(uGlowSideSoftness, SIDE_SOFT_EPSILON);
    if (uGlowSide == GLOW_SIDE_INSIDE  && d >  softEdge) discard;
    if (uGlowSide == GLOW_SIDE_OUTSIDE && d < -softEdge) discard;

    // --- Filament -----------------------------------------------------
    // Generalized-Gaussian profile with exponentially smooth falloff (matches
    // the base NeonRenderer so the two look identical):
    //
    //   core(ad) = exp(-ln(2) * (ad / sigma)^N)
    //
    // sigma = half-brightness radius (core = 0.5 at ad = sigma).
    // N = 2 * uFilamentFalloff controls the shape:
    //   uFilamentFalloff = 0.5 → N = 1   (Laplace — heavy tails, smooth peak)
    //   uFilamentFalloff = 1.0 → N = 2   (Gaussian — pure smooth falloff; default)
    //   uFilamentFalloff = 2.0 → N = 4   (platykurtic — flatter top, sharper shoulder)
    //   uFilamentFalloff = 5.0 → N = 10  (near-rectangular)
    //
    // The Gaussian has no power-law tail, so the filament reads as a clean
    // thin line with a naturally smooth roll-off.
    //
    // Peak at ad = 0 is always exactly 1.0.
    //
    // lineGate fades the filament from 0 at lineWidth = 0 up to full at
    // lineWidth = FILAMENT_MIN_HALF_WIDTH * 2, so lineWidth = 0 means "no
    // line" instead of a single-pixel bright dot.
    float halfWidth = uLineWidth * 0.5;
    float sigma     = max(halfWidth, 0.5);
    float N         = 2.0 * max(uFilamentFalloff, 1e-3);
    float core      = exp2(-pow(ad / sigma, N));
    float lineGate  = clamp(uLineWidth / (FILAMENT_MIN_HALF_WIDTH * 2.0), 0.0, 1.0);

    // --- Kernel widths ------------------------------------------------
    // The halo kernel is floored to haloFloor so the gather never beads into
    // dots, even at tiny glow radii. That floor must NOT manufacture a halo
    // when the user asked for none (glowRadius == 0): haloGate (below) fades
    // the halo's intensity from 0 at glowRadius = 0 up to full once
    // glowRadius reaches the floor, so glowRadius = 0 reads as "filament only".
    float haloFloor = uSampleSpacing * HALO_SPACING_FLOOR;
    float kg  = max(uGlowRadius,                       haloFloor);
    float kg2 = kg * kg;
    float bw  = max(uGlowRadius * BLOOM_REACH_TO_GLOW, uSampleSpacing * BLOOM_SPACING_FLOOR);
    float bw2 = bw * bw;

    // --- Additive gather --------------------------------------------------
    float glow      = 0.0;
    float bloom     = 0.0;
    vec3  acc       = vec3(0.0);
    float wsum      = 0.0;
    float wsumArc   = 0.0;
    float headWSum  = 0.0;

    int n = textureSize(uLoopSamplesTex, 0).x;
    float invNumSamples = 1.0 / float(max(n, 1));
    // Negate the time term so a positive hueRotationRate scrolls the colours
    // WITH the winding (i advances in the winding direction; REPEAT wrap handles
    // the negative LUT coordinate).
    float ti   = -uTime * uHueRotationRate;
    float dti  = invNumSamples;
    float invSegSigma = 1.0 / max(uSegmentLength * 0.5, 1e-3);
    float si   = 0.0;

    for (int i = 0; i < n; i++) {
        vec2  dv  = vPos - decodeSample(texelFetch(uLoopSamplesTex, ivec2(i, 0), 0));
        float dd  = dot(dv, dv);

        float g   = 1.0 / (dd + kg2);
        float arcW = arcInside(si, uArcStart, uArcLength, invNumSamples);
        float lg   = g * arcW;

        glow  += lg * sqrt(g);
        bloom += arcW / (dd + bw2);

        acc  += texture(uGradientLUT, vec2(ti, 0.5)).rgb * lg;

        wsum    += g;
        wsumArc += lg;

        // Travelling-segment head weight. The exp() bell is the most expensive
        // op in the loop, so skip it entirely in the common case where the
        // segment feature is off (uSegmentBoost == 0). This is a uniform
        // branch — coherent across the whole draw, so effectively free.
        if (uSegmentBoost > 0.0) {
            float segDist = abs(si - uSegmentPosition);
            segDist = min(segDist, 1.0 - segDist);
            float bell = exp(-(segDist * invSegSigma) * (segDist * invSegSigma));
            headWSum += (1.0 + uSegmentBoost * bell) * lg;
        } else {
            headWSum += lg; // headW == 1 → same as the bell branch with boost 0
        }

        ti  += dti;
        si  += dti;
    }
    glow  *= uSampleSpacing * kg2 * HALO_NORM_FACTOR;
    bloom *= uSampleSpacing * bw  * BLOOM_NORM_FACTOR;

    vec3 col = acc / max(wsum, WSUM_EPSILON);
    float headWAvg = headWSum / max(wsum, WSUM_EPSILON);

    float litFraction = wsumArc / max(wsum, WSUM_EPSILON);
    float filamentGate = smoothstep(0.5, 1.0, litFraction);

    // Halo visibility follows glowRadius (glowRadius == 0 -> filament only).
    float haloGate = clamp(uGlowRadius / max(haloFloor, 1e-4), 0.0, 1.0);

    vec3 result  = col * core  * FILAMENT_GAIN  * uIntensity * headWAvg * filamentGate * lineGate;
    result      += col * glow  * HALO_GAIN      * uIntensity * headWAvg * haloGate;
    result      += col * bloom * uBloomStrength * uIntensity * headWAvg;

    // --- One-sided cut ---
    if (uGlowSide == GLOW_SIDE_INSIDE)       result *= smoothstep( softEdge, -softEdge, d);
    else if (uGlowSide == GLOW_SIDE_OUTSIDE) result *= smoothstep(-softEdge,  softEdge, d);

    // --- Quad-edge fade: the draw quad ends at d == uQuadMargin (all in
    // scaled/FBO space). Fade the emission to zero over the last stretch so a
    // strong bloom never shows a hard rectangular cutoff where the quad clips
    // it — mirrors the base NeonRenderer so the two match. Interior pixels
    // have d < 0, well below the band.
    result *= 1.0 - smoothstep(uQuadMargin * 0.8, uQuadMargin, d);

    // --- Grade --------------------------------------------------------
    result = result / (result + vec3(TONE_MAP_SHOULDER));
    result = pow(result, vec3(GAMMA_EXPONENT));

    // Premultiplied-alpha output (coverage = brightest channel). Rendered into
    // the cleared-transparent half-res FBO with GL_ONE,GL_ONE_MINUS_SRC_ALPHA so
    // the FBO holds premultiplied colour + coverage, which the blit then
    // composites over background objects (core occludes, halo/bloom add).
    float alpha = clamp(max(result.r, max(result.g, result.b)), 0.0, 1.0);
    fragColor = vec4(result, alpha);
}

)shadersrc";

                static const char *const NEON_BLIT_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

// Pass 2 of the optimized neon: bilinear composite of the half-res neon FBO
// (premultiplied colour + coverage alpha) onto the backbuffer. The opaque-mode
// silhouette is handled entirely by the black-rect fullscreen pass drawn just
// before this blit in NeonOptimizedRenderer::Render — the black quad's
// analytic SDF anti-aliasing lands cleanly on rounded corners regardless of
// softness, whereas the old per-fragment discard here stair-stepped at any
// corner radius > 0.

in vec2 vPos;
out vec4 fragColor;

uniform sampler2D uSource;

void main() {
    vec2 uv = vPos * 0.5 + 0.5; // NDC [-1,1] (identity MVP) -> UV
    fragColor = texture(uSource, uv); // premultiplied colour + coverage alpha
}

)shadersrc";

                static const char *const BLACK_RECT_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

// Opaque-black pass drawn behind the neon when config.neon.opaque is on.
// Drawn as a fullscreen NDC quad so the fragment shader sees every pixel in the
// viewport; the silhouette comes from the analytic rounded-box SDF below, read
// from gl_FragCoord (NOT an interpolated varying). highp + gl_FragCoord keeps
// the SDF exact on mobile GLES (Mali/Tizen), where a mediump varying carrying
// pixel coordinates would lose precision and a vertex(highp)->fragment(mediump)
// varying mismatch can even fail to link.
//
//   BOTH    — black covers the whole viewport (coverage = 1 everywhere).
//   INSIDE  — black only where d <= softEdge (rect interior + feather); pixels
//             further outside stay transparent so the off-side shows through.
//   OUTSIDE — mirror of INSIDE.
//
// Boundaries are SDF-anti-aliased over ~1 px via fwidth(d).

#define GLOW_SIDE_BOTH    0
#define GLOW_SIDE_INSIDE  1
#define GLOW_SIDE_OUTSIDE 2

out vec4 fragColor;

uniform vec2  uRectSize;
uniform float uCornerRadius;
uniform vec2  uRectCenter; // rect centre in window pixels (gl_FragCoord space, y-up)
uniform int   uGlowSide;
uniform float uSoftEdge;   // matches the neon shader's softEdge

float sdRoundBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
    vec2  localPos = gl_FragCoord.xy - uRectCenter;
    vec2  halfSize = uRectSize * 0.5;
    float d        = sdRoundBox(localPos, halfSize, uCornerRadius);

    // Feather the cut over [-edge, +edge] so the black quad fades across the
    // same soft band the neon shader uses. Floor to fwidth(d) (which gives
    // ~2 screen px of AA gradient, since the smoothstep width is 2·edge):
    // 1 px was enough for axis-aligned edges but visibly stair-stepped on
    // rounded corners. 2 px stays smooth on curves; the extra softness is
    // imperceptible against black.
    float effectiveEdge = max(uSoftEdge, fwidth(d));

    float coverage = 1.0;
    if (uGlowSide == GLOW_SIDE_INSIDE) {
        coverage = 1.0 - smoothstep(-effectiveEdge, effectiveEdge, d);
    } else if (uGlowSide == GLOW_SIDE_OUTSIDE) {
        coverage = smoothstep(-effectiveEdge, effectiveEdge, d);
    }
    if (coverage <= 0.0) discard;

    // Premultiplied black for glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA):
    // opaque black where coverage == 1, smooth AA at the INSIDE/OUTSIDE cut, and
    // the off-side leaves the background untouched.
    fragColor = vec4(0.0, 0.0, 0.0, coverage);
}

)shadersrc";

                static const char *const PARTICLE_VERT_SRC = R"shadersrc(#version 330 core
precision highp float;

// Per-particle vertex attributes.
layout(location = 0) in vec2  aPos;   // rect-local coords (rect-centered)
layout(location = 1) in vec3  aColor; // RGB, linear.
layout(location = 2) in float aLife;  // fractional life remaining in [0, 1]
layout(location = 3) in float aSize;  // spawn size in pixels

uniform mat4 uMVP;

out vec3  vColor;
out float vLife;

void main() {
    gl_Position  = uMVP * vec4(aPos, 0.0, 1.0);
    // Shrink toward zero as the particle ages so they don't pop out of view.
    gl_PointSize = max(aSize * aLife, 1.0);
    vColor       = aColor;
    vLife        = aLife;
}

)shadersrc";

                static const char *const PARTICLE_FRAG_SRC = R"shadersrc(#version 330 core
precision highp float;

in vec3  vColor;
in float vLife;

out vec4 fragColor;

void main() {
    // gl_PointCoord ∈ [0, 1] across the point sprite. Recentre to [-0.5, 0.5]
    // and use radial distance to shape a soft round spark.
    vec2  uv = gl_PointCoord - vec2(0.5);
    float d  = length(uv) * 2.0;         // 0 at centre, 1 at edge.

    // Soft edge: full brightness inside 60% radius, smoothly fades to 0 at rim.
    float shape = 1.0 - smoothstep(0.6, 1.0, d);

    // Life fade in on the last 30% of the particle's life so newborns pop in
    // softly rather than appearing at full size.
    float birthFade = smoothstep(0.0, 0.15, vLife);
    float alpha     = shape * vLife * birthFade;

    if (alpha <= 0.0) { discard; }

    // Premultiplied so the renderer can composite with GL_ONE / one-minus-src-alpha
    // just like the neon shader does.
    fragColor = vec4(vColor * alpha, alpha);
}

)shadersrc";

        }
}

#endif
