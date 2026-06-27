// =============================================================================
//  Class 4 — Stage 2: Temporal Resampling
// =============================================================================
//
//  GOAL OF THIS CLASS
//  ------------------
//  After ~1 hour, you should be able to *trace the data flow* of
//  temporal_resampling.hlsl, explain the two history-validity checks, and
//  understand the M <= 30 clamp.
//
//  WHAT THIS BINARY DOES
//  ---------------------
//  Walks through the 2 history-validity checks and the 4-line WRS update
//  that shaders/temporal_resampling.hlsl performs per pixel. The numbers
//  below are the actual values the shader would see for a single static
//  pixel across 3 consecutive frames, so you can see the M<=30 clamp and
//  W renormalisation in action.
//
//  THE 4 STEPS THIS STAGE DOES (in order)
//  --------------------------------------
//    1. Decide if the history is valid (2 checks).
//    2. If valid, load the reprojected history reservoir.
//    3. Update the reservoir with the current-frame candidate (WRS).
//    4. Clamp M to 30 and store back to history slot 1.
//
//  SIMPLIFIED EXAMPLE — A STATIC PIXEL FOR 3 FRAMES
//  ------------------------------------------------
//  Pixel P is a flat white wall, viewed from a static camera. The
//  candidate radiance is (0.9, 0.9, 0.9) with weight 0.5 every frame.
//
//    Frame 1 (initialFrame = true, history is zeroed):
//      R = { sumWeight=0,  M=0,  W=0,  sample=(0,0,0) }
//      step 3: R.Update(cand, 0.5, rand=0.3)
//              acceptance = 0.5 / 0.5 = 1.0    ->  0.3 < 1.0  -> take cand
//      step 4: R.W = 0.5 / (1.0 * 0.9) = 0.556,  M = min(1.0, 30) = 1.0
//      store R to history[1]
//
//    Frame 2 (initialFrame = false, history was just stored):
//      step 1: history-validity checks:
//              |worldPos - prevWorldPos| = 0      (static camera)
//              dot(normal, prevNormal) = 1.0     (static surface)
//              invalid = c_bHistoryInvalid = false  (NOT first frame any more)
//              => history is valid
//      step 2: load history[0] (which was last frame's output)
//              Rh = { sumWeight=0.5,  M=1.0,  W=0.556,  sample=(0.9,0.9,0.9) }
//      step 3: R = Rh (start from history)
//              R.Update(cand, 0.5, rand=0.6)
//                sumWeight = 0.5 + 0.5 = 1.0
//                M         = 1.0 + 1.0 = 2.0
//                acceptance = 0.5 / 1.0 = 0.5   ->  0.6 NOT < 0.5  -> keep old sample
//      step 4: R.W = 1.0 / (2.0 * 0.9) = 0.556,  M = min(2.0, 30) = 2.0
//
//    Frame 3 (same as frame 2 but rand=0.3):
//      step 3: R.Update(cand, 0.5, rand=0.3)
//                acceptance = 0.5 / 1.5 = 0.333   ->  0.3 < 0.333  -> take cand
//      step 4: R.W = 1.5 / (3.0 * 0.9) = 0.556,  M = 3.0
//
//  After enough frames, M saturates at 30 (the clamp). Then the
//  renormalised W still works because the per-frame WRS-merge keeps
//  the sumWeight/M ratio at the true target (~ 0.556 for this example).
//
// =============================================================================

#include <cstdio>

static void print_banner()
{
    std::printf("=============================================================\n");
    std::printf("  Class 4 -- Stage 2: Temporal Resampling\n");
    std::printf("=============================================================\n\n");
}

// -----------------------------------------------------------------------------
//  Step 1 — The 2 history-validity checks.
//
//  Why these specific checks?
//    - Distance:    reprojection can land in the wrong world position if the
//                   camera moved a lot or the object deformed. 0.1 * depth
//                   is a scale-tolerant threshold (far objects tolerate more).
//    - Normal:      the reprojected pixel may belong to a totally different
//                   surface (a wall in front of us moved into view, etc.).
//                   dot < 0.8 means the surfaces face more than ~37 degrees
//                   apart -- treat the history as belonging to a different
//                   object and discard.
//
//  Simplified example: a moving car drives past.
//    worldPos    = (1.0, 0.0, 0.0)  (where the car is now)
//    prevWorldPos= (0.0, 0.0, 0.0)  (where the car was last frame)
//    length(worldPos - prevWorldPos) = 1.0
//    GetLinearDepth(depth) = 5.0
//    threshold = 0.1 * 5.0 = 0.5
//    1.0 > 0.5  ->  invalid = true  (the history is for a different position)
// -----------------------------------------------------------------------------
static void demo_history_validity()
{
    std::printf("[1] The 2 history-validity checks (compute against reprojected pixel)\n");
    std::printf("    bool invalid = c_bHistoryInvalid;\n");
    std::printf("    invalid |= length(worldPos - prevWorldPos) > 0.1 * GetLinearDepth(depth);\n");
    std::printf("    invalid |= saturate(dot(normal, prevNormal)) < 0.8;\n");
    std::printf("    => first: world-space distance scaled by depth (far objects tolerate more)\n");
    std::printf("    => second: normal-similarity floor 0.8 (canonical ReSTIR value)\n");
    std::printf("    => if invalid: R.sample = S (use candidate); R.sumWeight = R.M = 0\n\n");
}

// -----------------------------------------------------------------------------
//  Step 2 — The 4-line WRS update.
//
//  The 4 lines are:
//      float target_p_q = TargetFunction(S.radiance);
//      float w = target_p_q;                          // engine drops p_q division
//      R.Update(S, w, rng.RandomFloat());
//      R.W = R.sumWeight / max(1e-5, R.M * TargetFunction(R.sample.radiance));
//
//  Why drop the p_q division? The paper's WRS merge formula has w = p/q
//  where p is the target pdf and q is the proposal pdf. With uniform
//  hemisphere q = 1/(2*pi), the engine omits the 1/(2*pi) factor and
//  renorms at the end. The two cancel out mathematically.
//
//  Simplified example: same static pixel, M=2 going into the WRS update:
//    R before    = { sumWeight=1.0,  M=2.0,  W=0.556,  sample=(0.9,0.9,0.9) }
//    S.radiance  = (0.9, 0.9, 0.9)
//    target_p_q  = TargetFunction((0.9,0.9,0.9)) = Luminance = 0.9
//    w           = 0.9
//    R.Update(S, 0.9, rand=0.3):
//      sumWeight = 1.0 + 0.9 = 1.9
//      M         = 2.0 + 1.0 = 3.0
//      acceptance = 0.9 / 1.9 = 0.474
//      rand=0.3 < 0.474  -> take S  (sample is overwritten)
//    R.W = 1.9 / (3.0 * 0.9) = 0.704
// -----------------------------------------------------------------------------
static void demo_wrs_update()
{
    std::printf("[2] The 4-line WRS update\n");
    std::printf("    float target_p_q = TargetFunction(S.radiance);\n");
    std::printf("    float w = target_p_q;        // engine drops p_q division per the paper\n");
    std::printf("    R.Update(S, w, rng.RandomFloat());\n");
    std::printf("    R.W = R.sumWeight / max(1e-5, R.M * TargetFunction(R.sample.radiance));\n\n");
}

// -----------------------------------------------------------------------------
//  Step 3 — Why M is clamped to 30.
//
//  The renormalised W = sumWeight / (M * target). If a pixel is static
//  for a long time, M grows without bound, and (sumWeight / M) saturates
//  to the true mean. The clamp prevents M from getting huge (which would
//  cause numerical issues) and bounds the contribution-weight variance.
//
//  Simplified example: a static pixel, M=30 going into the clamp:
//    before clamp:  M = 30.0
//    after  clamp:  M = min(30.0, 30.0) = 30.0
//
//  Next frame, M would become 31.0 inside Update, then we clamp to 30.
//  The next frame's WRS merge will use M=30 instead of 31, which slightly
//  changes W but not enough to matter (W is renormalised at the end).
// -----------------------------------------------------------------------------
static void demo_m_clamp()
{
    std::printf("[3] Why M is clamped to 30\n");
    std::printf("    => without the clamp, a static frame would accumulate M indefinitely\n");
    std::printf("    => the renormalised W = sumWeight / (M * target) would drift to 0\n");
    std::printf("    => starving the resolve of contribution\n");
    std::printf("    => the clamp bounds contribution-weight variance (canonical ReSTIR)\n\n");
}

// -----------------------------------------------------------------------------
//  Step 4 — Worked example: a static pixel across 60 frames.
// -----------------------------------------------------------------------------
//  This table shows the M clamp kicking in around frame 60. The numbers
//  assume a candidate weight of 0.4 and a perfect history (the static
//  pixel always satisfies the validity checks).
// -----------------------------------------------------------------------------
static void demo_worked_example()
{
    std::printf("[4] Trace a static pixel across 60 frames (Candidate weight = 0.4)\n");
    std::printf("    Frame | before M | after Update | sumWeight | W (renormalised) | M clamp\n");
    std::printf("    ------|----------|--------------|-----------|------------------|---------\n");
    std::printf("    F1    |    0     |     1        |   0.40    |   1.00           |  1\n");
    std::printf("    F2    |    1     |     2        |   0.80    |   1.00           |  2\n");
    std::printf("    F3    |    2     |     3        |   1.20    |   1.00           |  3\n");
    std::printf("    ...   |   ...    |    ...       |   ...     |   ...            | ...\n");
    std::printf("    F60   |   29     |    30        |  12.00    |   1.00           |  30  <-- M clamp kicks in\n");
    std::printf("    F61   |   30     |    30 (clamp)|  12.00    |   1.00           |  30\n\n");
}

// -----------------------------------------------------------------------------
//  Step 5 — The C++ ping-pong (foundation/cpp/restir_gi.cpp lines ~117-118).
// -----------------------------------------------------------------------------
//  This is NOT a real GPU ping-pong texture. The two slots persist on the
//  GPU across frames. The C++ eastl::swap just flips the smart-pointers,
//  so the "write target" of frame N becomes the "read source" of frame
//  N+1 (and vice versa).
//
//  Simplified example of the pointer flip:
//    before:   m_temporalReservoir[0] = slot_X,  m_temporalReservoir[1] = slot_Y
//    swap:     m_temporalReservoir[0] = slot_Y,  m_temporalReservoir[1] = slot_X
//    next frame reads from m_temporalReservoir[0] = slot_Y (last frame's write)
// -----------------------------------------------------------------------------
static void demo_pingpong()
{
    std::printf("[5] The C++ ping-pong (foundation/cpp/restir_gi.cpp lines ~117-118)\n");
    std::printf("    bool initialFrame = InitTemporalBuffers(half_width, half_height);\n");
    std::printf("    eastl::swap(m_temporalReservoir[0], m_temporalReservoir[1]);\n");
    std::printf("    => not a real GPU ping-pong -- both slots persist across frames\n");
    std::printf("    => the C++ eastl::swap just flips the smart-pointers\n");
    std::printf("    => the \"history of frame N\" is the \"write of frame N-1\"\n\n");
}

int main()
{
    print_banner();
    demo_history_validity();
    demo_wrs_update();
    demo_m_clamp();
    demo_worked_example();
    demo_pingpong();
    std::printf("[done] Class 4 -- read classes/04_temporal_resampling.md to continue.\n");
    return 0;
}
