// =============================================================================
//  reservoir.hlsli  --  Class 2: The Reservoir Data Model
// -----------------------------------------------------------------------------
//  FILE EXTENSION NOTE
//  -------------------
//  The .hlsli suffix stands for "HLSL Include". It is RealEngine's
//  convention for HLSL headers -- files that are #include'd by other
//  shaders but never compiled on their own (DXC/FXC would error if you
//  tried to compile this file directly because it has no entry point).
//  The sibling .hlsl files (initial_sampling.hlsl, temporal_resampling.hlsl,
//  spatial_resampling.hlsl, restir_resolve.hlsl) DO have entry points and
//  ARE compiled -- see those files for the actual compute kernels.
//
//  WHAT THIS FILE TEACHES
//  ----------------------
//  After Class 2 you should be able to write the Reservoir struct from
//  memory and recite the WRS update rule. The struct holds 4 fields that
//  summarise a stream of weighted samples:
//      Sample  sample;     // the currently-selected sample
//      float   sumWeight;  // sum of every w_i ever Updated
//      float   M;          // count of candidates ever seen
//      float   W;          // unbiased contribution weight
//                          //   = sumWeight / (M * TargetFunction(sample))
//
//  THE TWO ALGORITHMS
//  ------------------
//    Update(s_new, w_new, random)  -- streaming update with one candidate.
//    Merge(r, target_pdf, random)  -- combine with another reservoir.
//
//  SIMPLIFIED EXAMPLE -- THE 4-LINE WRS UPDATE
//  ------------------------------------------
//  We are computing a one-sample-per-frame estimator. Each frame we get
//  one new candidate sample S with weight w. The WRS update is:
//
//      1. sumWeight += w;                // add this weight to the running sum
//      2. M         += 1;                // count this candidate
//      3. p         = w / max(sumWeight, 1e-5);   // acceptance probability
//      4. if (random < p)  sample = S;   // roll the dice; if accepted, take S
//
//  Mathematically the reservoir is a *streaming* importance-sampling
//  estimator: the expected value of W * sample is the same as if you had
//  kept every sample and re-normalised at the end. The 4 fields and the
//  4 lines give you that for free, with O(1) memory and O(1) update cost.
// =============================================================================

#pragma once

// The engine's common.hlsli gives us: SceneCB, Luminance, etc.
// We #include "common.hlsli" (no `../` -- the educational build sets
// foundation/shaders/ as the include path for the per-class shaders).
#include "common.hlsli"

// -----------------------------------------------------------------------------
//  Sample -- the data the reservoir "wins".
//  A Sample is one weighted candidate. The fields are commented in the
//  engine source because the first three are reserved for future use
//  (jacobian, visibility, geometry) but the algorithm only needs radiance
//  and the hit distance for now.
// -----------------------------------------------------------------------------
struct Sample
{
    //float3 visibilePosition;   // reserved for future use (jacobian computation)
    //float3 visibileNormal;     // reserved for future use
    //float3 samplePosition;     // reserved for future use
    //float3 sampleNormal;       // reserved for future use

    float3 radiance;     // the chosen sample's radiance (3 components)
    float  hitT;         // the hit distance (used for variance / reprojection)
    uint   rayDirection; // octahedral-encoded 16-bit direction
};

// -----------------------------------------------------------------------------
//  Reservoir -- the streaming weighted-reservoir-sample (WRS) estimator.
//  4 fields, 2 methods. This is the entire data model in one struct.
// -----------------------------------------------------------------------------
struct Reservoir
{
    // ---- 4 fields ----
    Sample  sample;     // the sample currently "selected" by WRS
    float   sumWeight;  // sum of every w_i ever seen
    float   M;          // count of candidates ever seen
    float   W;          // unbiased contribution weight -- renormalised at end of pass

    // -------------------------------------------------------------------------
    //  Update -- try to add a single new candidate s_new with weight w_new.
    //
    //  Simplified example with concrete numbers:
    //    Before:  sample = X, sumWeight = 0.7, M = 2.0, W = 0.5
    //    Call:    Update(S, w=0.5, random=0.3)
    //    Step 1:  sumWeight = 0.7 + 0.5 = 1.2
    //    Step 2:  M         = 2.0 + 1   = 3.0
    //    Step 3:  acceptance = 0.5 / 1.2 = 0.417
    //    Step 4:  0.3 < 0.417  ->  take S  (return true)
    //    After:   sample = S, sumWeight = 1.2, M = 3.0
    // -------------------------------------------------------------------------
    bool Update(Sample s_new, float w_new, float random)
    {
        // -- Step 1: add this candidate's weight to the running sum
        sumWeight += w_new;

        // -- Step 2: increment the count of candidates seen
        M += 1;

        // -- Step 3: compute the acceptance probability
        //   max(., 1e-5) avoids divide-by-zero on the very first Update.
        if (random < w_new / max(sumWeight, 0.00001)) //avoid divide by 0
        {
            // -- Step 4: take the new sample
            sample = s_new;
            return true;            // we just overwrote the reservoir
        }

        return false;               // the old sample wins this round
    }

    // -------------------------------------------------------------------------
    //  Merge -- combine with another reservoir r.
    //
    //  This is what the temporal pass does (r = previous-frame reservoir)
    //  and what the spatial pass does (r = a neighbour pixel's reservoir).
    //
    //  Simplified example with concrete numbers:
    //    R_self  = { sumWeight=1.0, M=2.0, W=0.5, sample=A }
    //    R_other = { sumWeight=4.0, M=4.0, W=1.0, sample=B }
    //    Call:    R_self.Merge(R_other, target_pdf=1.0, random=0.5)
    //      step A: M0 = R_self.M = 2.0
    //      step B: Update(R_other.sample=B, w = 1.0*1.0*4.0 = 4.0, random=0.5)
    //                sumWeight = 1.0 + 4.0 = 5.0
    //                M         = 2.0 + 1.0 = 3.0
    //                acceptance = 4.0 / 5.0 = 0.8
    //                0.5 < 0.8  ->  take B  (return true)
    //      step C: R_self.M = M0 + R_other.M = 2.0 + 4.0 = 6.0
    //    After:   R_self = { sumWeight=5.0, M=6.0, sample=B }
    // -------------------------------------------------------------------------
    bool Merge(Reservoir r, float target_pdf, float random)
    {
        // -- Step A: save the local M so we can restore it after Update.
        //   (Update will bump M to M+1, but the correct semantics is
        //   M_new = M_old + r.M -- we want the sum, not the increment.)
        float M0 = M;

        // -- Step B: feed the neighbour's *selected* sample into our own
        //   Update, weighted by: target_pdf * r.W * r.M
        //   The target_pdf is the engine's TargetFunction at the neighbour's
        //   sample; r.W and r.M are the neighbour's contribution weight and
        //   candidate count.
        bool updated = Update(r.sample, target_pdf * r.W * r.M, random);

        // -- Step C: M accumulates as the sum (not the increment)
        M = M0 + r.M;

        return updated;
    }
};

// -----------------------------------------------------------------------------
//  TargetFunction -- the "importance" function for importance sampling.
//  For ReSTIR GI this is just the luminance of the radiance. The paper
//  uses luminance; a 3-component color would work but luminance is the
//  canonical scalar target for RGB integration.
// -----------------------------------------------------------------------------
float TargetFunction(float3 radiance)
{
    //Luminance(radiance * brdf * NdotL);   // (alternative: include BRDF cosine)
    return Luminance(radiance);
}

// -----------------------------------------------------------------------------
//  FullScreenPosition -- the "rotate which corner I own" trick.
//
//  This helper converts a half-res position to the full-res position it
//  "owns" this frame. The 4 corner offsets rotate with frameIndex so that
//  every full-res pixel is directly written once every 4 frames.
//
//  Simplified example:
//    halfScreenPos = (10, 20)
//    frameIndex    = 7  (so 7 % 4 = 3)
//    offset[3]     = (0, 1)
//    return        = (10*2 + 0, 20*2 + 1) = (20, 41)
//
//  Used by:
//    - initial_sampling.hlsl   (to read the G-buffer)
//    - temporal_resampling.hlsl
//    - spatial_resampling.hlsl
//    - restir_resolve.hlsl     (for the bilinear gather UV)
// -----------------------------------------------------------------------------
uint2 FullScreenPosition(uint2 halfScreenPos)
{
    // The 4 corners of a 2x2 quad, in (x, y) order.
    // Index 0 -> (1,1) (BR), 1 -> (1,0) (TR), 2 -> (0,0) (TL), 3 -> (0,1) (BL)
    static const uint2 offsets[4] =
    {
        uint2(1, 1),   // frameIndex % 4 == 0
        uint2(1, 0),   // frameIndex % 4 == 1
        uint2(0, 0),   // frameIndex % 4 == 2
        uint2(0, 1)    // frameIndex % 4 == 3
    };

    // 2x scale + rotating offset
    return halfScreenPos * 2 + offsets[SceneCB.frameIndex % 4];
}
