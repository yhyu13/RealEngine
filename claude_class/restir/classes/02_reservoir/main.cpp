// =============================================================================
//  Class 2 — The Reservoir Data Model
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour, you should be able to *write the Reservoir struct from
//  memory*, recite the WRS update rule, and explain what M and W represent
//  mathematically.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  This demo runs the *same* WRS Update / Merge logic that the HLSL in
//  shaders/reservoir.hlsli uses, but on the CPU, so you can verify the
//  reservoir estimator numerically before reading the HLSL.
//
//  THREE EXPERIMENTS BELOW
//  -----------------------
//    [1] demo_streaming_convergence() -- 1000 trials of "push 1 candidate".
//         You should see the renormalised W converge to the true mean weight.
//    [2] demo_temporal_merge()        -- the WRS update with 2 candidates,
//         the canonical temporal-merge case (one A, one B).
//    [3] demo_two_reservoir_merge()   -- the merge op (R <- R + R') that
//         the spatial stage uses, with 4 candidates on each side.
//
//  THE 4 FIELDS OF A RESERVOIR (mnemonic)
//  --------------------------------------
//      Sample sample;     // the sample currently "selected" by WRS
//      float  sumWeight;  // sum of every w_i ever seen
//      float  M;          // count of candidates ever seen
//      float  W;          // unbiased contribution weight  = sumWeight / (M * p_hat)
//
//  SIMPLIFIED EXAMPLE — WHY 4 FIELDS ARE ENOUGH
//  --------------------------------------------
//  A naive importance-sampled estimator keeps a list of all samples:
//
//      struct Naive {
//          vector<Sample> samples;     // unbounded memory
//          float sumW;                 // sum of weights
//      };
//
//  The Reservoir is equivalent but stores ONLY the current winner plus
//  four summary scalars. The "winning" sample changes via a 4-line WRS
//  update, and the expected value of W is the same as if you had kept
//  every sample. That's the streaming-estimator trick.
//
// =============================================================================

#include <cstdio>
#include <cmath>
#include <random>
#include <vector>

// -----------------------------------------------------------------------------
//  CPU mirror of the HLSL Sample / Reservoir (byte-for-byte semantics).
//
//  We use a scalar `radiance` proxy for the 3-component HLSL radiance
//  because the math is the same; the spatial class shows the 3-component
//  case. The real HLSL struct lives in shaders/reservoir.hlsli.
// -----------------------------------------------------------------------------
struct Sample
{
    float         radiance;   // 3 components in HLSL; 1 here for clarity
    float         hitT;
    unsigned int  rayDir;
};

struct Reservoir
{
    Sample  sample     = {};
    float   sumWeight  = 0.0f;   // running sum of every w_i ever Updated
    float   M          = 0.0f;   // count of Update calls (or sum of r.M on Merge)
    float   W          = 0.0f;   // unbiased contribution weight, recomputed each pass

    // -------------------------------------------------------------------------
    //  Update: try to add a new candidate to the reservoir.
    //
    //  The 4-line algorithm:
    //      1. sumWeight += w_new
    //      2. M         += 1
    //      3. acceptance probability = w_new / max(sumWeight, eps)
    //      4. if (random < acceptance) sample = s_new
    //
    //  Returns true iff s_new just overwrote the sample (used by the spatial
    //  pass to track which target_pdf to renormalise against at the end).
    // -------------------------------------------------------------------------
    bool Update(Sample s_new, float w_new, float random)
    {
        // Step 1: add this candidate's weight to the running sum
        sumWeight += w_new;

        // Step 2: increment the count of candidates seen
        M += 1.0f;

        // Step 3: compute the acceptance probability
        // (The max(., 1e-5) avoids divide-by-zero on the very first Update.)
        float acceptance = w_new / std::max(sumWeight, 1e-5f);

        // Step 4: roll the dice; if random < acceptance, take the new sample
        if (random < acceptance)
        {
            sample = s_new;
            return true;            // we just overwrote the reservoir
        }
        return false;               // the old sample wins this round
    }

    // -------------------------------------------------------------------------
    //  Merge: combine with another reservoir r.
    //
    //  The temporal pass does this with r = the previous-frame reservoir.
    //  The spatial pass does this with r = a neighbour pixel's reservoir.
    //
    //  The key line: Update(r.sample, target_pdf * r.W * r.M, random)
    //  This re-weights the neighbour's sample by ITS weight times ITS count,
    //  scaled by the target function at that sample. That is the standard
    //  ReSTIR merge formula from the paper.
    //
    //  After the call, M accumulates (M_self + r.M).
    // -------------------------------------------------------------------------
    bool Merge(const Reservoir& r, float target_pdf, float random)
    {
        // Save the local M so we can restore it AFTER the Update call
        // (Update bumps M to M+1, but we want M to become M + r.M, not M+1).
        float M0 = M;

        // Feed the neighbour's *selected* sample into our own Update,
        // weighted by: target_pdf(this sample) * r.W * r.M
        bool updated = Update(r.sample, target_pdf * r.W * r.M, random);

        // Restore M to be the sum, not the increment.
        M = M0 + r.M;
        return updated;
    }
};

// TargetFunction is just the luminance of the radiance (scalar proxy here).
static float TargetFunction(float radiance) { return radiance; }

// Recompute W at the end of every pass. W is the unbiased contribution weight
// and is NOT stored incrementally — we always derive it from sumWeight, M,
// and the target function at the currently-selected sample.
static void recompute_W(Reservoir& r)
{
    r.W = r.sumWeight / std::max(1e-5f, r.M * TargetFunction(r.sample.radiance));
}

// =============================================================================
//  [1] demo_streaming_convergence
//  ------------------------------
//  Push 1000 single candidates, each with the SAME true weight 0.4, and
//  watch W converge to 0.4. This is the simplest possible "1-sample per
//  frame" experiment and shows that the streaming reservoir has the same
//  statistical behaviour as if you had kept every sample.
// =============================================================================
static void demo_streaming_convergence()
{
    std::printf("[1] Streaming convergence: 1000 trials, 1 candidate per trial\n");
    std::printf("    True target = 0.4  (every candidate has w=0.4, radiance=1.0)\n");
    std::printf("    Expected W  = 0.4  (sumWeight / (M * TargetFunction) = M*0.4 / (M*1) = 0.4)\n\n");

    constexpr int    N          = 1000;
    constexpr float  trueTarget = 0.4f;

    // Pseudo-random number generator. We seed deterministically so the
    // printed numbers are reproducible across runs.
    std::mt19937 rng(12345);
    std::uniform_real_distribution<float> uniform01(0.0f, 1.0f);

    Reservoir r;
    Sample s = { /*radiance=*/ 1.0f, /*hitT=*/ 0.0f, /*rayDir=*/ 0u };

    // The milestones at which we print the running mean of W. These are
    // picked to show convergence in log-spaced steps.
    int milestones[] = { 1, 2, 5, 10, 30, 100, 300, 1000 };
    int nextMilestone = 0;
    int numMilestones = (int)(sizeof(milestones) / sizeof(milestones[0]));

    double sumW = 0.0;     // for the running-mean display
    for (int i = 1; i <= N; ++i)
    {
        // Step A: draw a random number in [0, 1) -- the WRS "dice roll"
        float u = uniform01(rng);

        // Step B: try to add candidate s with weight trueTarget
        r.Update(s, trueTarget, u);
        recompute_W(r);

        // Step C: accumulate for the running mean
        sumW += r.W;

        // Step D: print at the next milestone (if any)
        if (nextMilestone < numMilestones && i == milestones[nextMilestone])
        {
            std::printf("    after M=%4d  :  W = %.4f   (running mean = %.4f)\n",
                        i, r.W, sumW / i);
            ++nextMilestone;
        }
    }
    std::printf("\n    => After many trials, W converges to the true target = 0.4.\n");
    std::printf("    => This is the unbiased-importance-sampling estimator in a 4-field struct.\n\n");
}

// =============================================================================
//  [2] demo_temporal_merge
//  -----------------------
//  The temporal stage does ONE Update per frame, then merges with the
//  reprojected previous-frame reservoir. This demo shows the Update side
//  with two concrete candidates A and B.
//
//  Walkthrough:
//    - frame 1: empty reservoir, push candidate A (w=0.5, rand=0.3)
//               0.3 < 0.5/0.5 = 1.0  => A wins
//               after: M=1, sumWeight=0.5, W=0.5/1.0 = 1.0
//    - frame 2: push candidate B (w=0.2, rand=0.3)
//               0.3 < 0.2/0.7 = 0.286  => 0.3 is NOT less, so A wins again
//               after: M=2, sumWeight=0.7, W=0.7/2.0 = 1.0
//    => same W, but M doubled: more candidates "seen".
// =============================================================================
static void demo_temporal_merge()
{
    std::printf("[2] Temporal merge: 2 candidates, weights 0.5 and 0.2\n\n");

    Reservoir history;            // empty reservoir (M=0, sumWeight=0)
    Sample    candidateA = { /*radiance=*/ 1.0f, 0.0f, 0u };
    Sample    candidateB = { /*radiance=*/ 1.0f, 0.0f, 0u };

    // ---- First update: A with weight 0.5, dice roll 0.3 ----
    //  Step 1: sumWeight = 0 + 0.5 = 0.5
    //  Step 2: M         = 0 + 1   = 1.0
    //  Step 3: acceptance = 0.5 / max(0.5, 1e-5) = 1.0
    //  Step 4: random=0.3 < 1.0  => take A. Return true.
    history.Update(candidateA, /*w=*/0.5f, /*random=*/0.3f);
    recompute_W(history);
    std::printf("    after Update(A=0.5, rand=0.3):\n");
    std::printf("      M=%.1f  sumWeight=%.3f  W=%.3f\n",
                history.M, history.sumWeight, history.W);
    std::printf("      -> 0.3 < 0.5/0.5 = 1.0, so A wins.\n\n");

    // ---- Second update: B with weight 0.2, dice roll 0.3 ----
    //  Step 1: sumWeight = 0.5 + 0.2 = 0.7
    //  Step 2: M         = 1.0 + 1   = 2.0
    //  Step 3: acceptance = 0.2 / 0.7 = 0.286
    //  Step 4: random=0.3 is NOT less than 0.286  => keep A. Return false.
    history.Update(candidateB, /*w=*/0.2f, /*random=*/0.3f);
    recompute_W(history);
    std::printf("    after Update(B=0.2, rand=0.3):\n");
    std::printf("      M=%.1f  sumWeight=%.3f  W=%.3f\n",
                history.M, history.sumWeight, history.W);
    std::printf("      -> 0.3 NOT < 0.2/0.7 = 0.286, so A wins again.\n\n");

    std::printf("    => Same final W, but M=2: the reservoir \"saw\" 2 candidates\n");
    std::printf("       even though only 1 was kept. That's the streaming trick.\n\n");
}

// =============================================================================
//  [3] demo_two_reservoir_merge
//  ---------------------------
//  The spatial stage calls Merge(), not Update(). This demo shows that
//  Merge combines two reservoirs into one, accumulating M as the SUM
//  (4 + 4 = 8), and re-normalising W against the new M.
//
//  Simplified example of what the spatial shader does on pass 0:
//      for each of 8 neighbours Rn:
//          Rs.Merge(Rn, TargetFunction(Rn.sample.radiance), rng.RandomFloat())
//      Rs.W = Rs.sumWeight / (Rs.M * selected_target_p)
// =============================================================================
static void demo_two_reservoir_merge()
{
    std::printf("[3] Two-reservoir merge:  R <- R + R', both warmed up with 4 candidates\n\n");

    Reservoir R_self, R_nb;
    Sample s = { /*radiance=*/ 1.0f, 0.0f, 0u };

    // ---- Warm up each reservoir with 4 candidates, weight 1.0 each ----
    //  After 4 Updates with weight 1.0 and a small random:
    //    sumWeight = 4.0, M = 4.0, W = 4.0 / (4.0 * 1.0) = 1.0
    for (int i = 0; i < 4; ++i)
    {
        R_self.Update(s, /*w=*/1.0f, /*random=*/0.1f);
        R_nb  .Update(s, /*w=*/1.0f, /*random=*/0.1f);
    }
    recompute_W(R_self);
    recompute_W(R_nb);

    std::printf("    before merge:  M_self=%.1f W_self=%.3f   M_nb=%.1f W_nb=%.3f\n",
                R_self.M, R_self.W, R_nb.M, R_nb.W);

    // ---- Merge R_nb into R_self ----
    //  The merge formula: target_pdf * r.W * r.M
    //  For unit-weight, unit-radiance samples:  1.0 * 1.0 * 4 = 4.0
    //  The Update inside Merge sees w_new = 4.0, which is very likely to
    //  take the neighbour's sample (acceptance = 4 / (4+4) = 0.5, so
    //  random=0.5 is a coin flip).
    R_self.Merge(R_nb, /*target_pdf=*/1.0f, /*random=*/0.5f);
    recompute_W(R_self);

    std::printf("    after  merge:  M_self=%.1f W_self=%.3f\n", R_self.M, R_self.W);
    std::printf("    => M accumulates (4 + 4 = 8), W is renormalised against the new M.\n\n");
}

// =============================================================================
//  Main — call each demo in order, then exit.
// =============================================================================
int main()
{
    std::printf("=============================================================\n");
    std::printf("  Class 2 -- The Reservoir Data Model (CPU demo)\n");
    std::printf("=============================================================\n\n");
    demo_streaming_convergence();
    demo_temporal_merge();
    demo_two_reservoir_merge();
    std::printf("[done] Class 2 -- read classes/02_reservoir.md to continue.\n");
    return 0;
}
