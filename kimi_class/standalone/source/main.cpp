// ReSTIR_Kimi standalone executable
// A minimal, engine-free demonstration of Weighted Reservoir Sampling (WRS)
// and the ReSTIR GI reservoir data flow, for learning and smoke-test purposes.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

// ============================================================================
// Minimal math types (no engine dependency)
// ============================================================================
struct float3
{
    float x, y, z;
    float3() = default;
    float3(float v) : x(v), y(v), z(v) {}
    float3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    float3 operator+(const float3& o) const { return float3(x + o.x, y + o.y, z + o.z); }
    float3 operator-(const float3& o) const { return float3(x - o.x, y - o.y, z - o.z); }
    float3 operator*(float s) const { return float3(x * s, y * s, z * s); }
    float3 operator-() const { return float3(-x, -y, -z); }
};

inline float dot(const float3& a, const float3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float length(const float3& v)
{
    return std::sqrt(dot(v, v));
}

inline float3 normalize(const float3& v)
{
    float len = length(v);
    return len > 0.0f ? v * (1.0f / len) : float3(0.0f);
}

// ============================================================================
// Reservoir: the heart of ReSTIR GI
//
// Reservoir stores one sample y and the sum of weights w_sum.
// M is the number of samples seen so far (unbiased denominator).
// W is the unbiased contribution weight = w_sum / (M * p(y)).
// ============================================================================
struct Reservoir
{
    uint32_t y = 0;       // selected sample index
    float w_sum = 0.0f;   // sum of target weights
    uint32_t M = 0;       // number of samples processed
    float W = 0.0f;       // unbiased contribution weight

    void reset()
    {
        y = 0;
        w_sum = 0.0f;
        M = 0;
        W = 0.0f;
    }

    // Weighted Reservoir Sampling update.
    // sample_index : candidate sample index
    // weight       : target function p_hat(sample)
    // rng          : random number in [0, 1)
    void update(uint32_t sample_index, float weight, float rng)
    {
        w_sum += weight;
        M += 1;

        // Accept candidate with probability weight / w_sum
        if (rng * w_sum < weight)
        {
            y = sample_index;
        }
    }

    // Combine another reservoir into this one (spatial / temporal reuse).
    // The canonical ReSTIR combination: treat the incoming reservoir's
    // selected sample as one candidate with weight = W * p_hat(y).
    void combine(const Reservoir& other, float p_hat_y, float rng)
    {
        if (other.M == 0)
        {
            return;
        }

        uint32_t sample_index = other.y;
        float weight = p_hat_y * other.W * static_cast<float>(other.M);

        uint32_t M0 = M;
        update(sample_index, weight, rng);

        // Track M as the sum of processed samples for unbiased W.
        M = M0 + other.M;
    }

    void finalize(float p_hat_y)
    {
        if (M > 0 && p_hat_y > 0.0f)
        {
            W = w_sum / (static_cast<float>(M) * p_hat_y);
        }
        else
        {
            W = 0.0f;
        }
    }
};

// ============================================================================
// Synthetic scene: emissive triangles on a hemisphere, viewed from origin.
// ============================================================================
struct EmissiveTriangle
{
    float3 center;
    float3 normal;
    float area;
    float3 radiance;
    float target_value; // cached p_hat for the current shading point
};

inline float3 sample_hemisphere_cosine(std::mt19937& rng)
{
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    float u1 = u01(rng);
    float u2 = u01(rng);
    float r = std::sqrt(u1);
    float theta = 6.283185307f * u2;
    float x = r * std::cos(theta);
    float y = r * std::sin(theta);
    float z = std::sqrt(1.0f - u1);
    return float3(x, y, z);
}

std::vector<EmissiveTriangle> build_scene(std::mt19937& rng, uint32_t count, float radius)
{
    std::vector<EmissiveTriangle> scene;
    scene.reserve(count);

    std::uniform_real_distribution<float> u01(0.0f, 1.0f);

    for (uint32_t i = 0; i < count; ++i)
    {
        // Uniform direction on the upper hemisphere.
        float theta = 6.283185307f * u01(rng);
        float u = u01(rng);
        float phi = std::acos(u); // 0..90 degrees
        float sp = std::sin(phi);
        float3 dir = normalize(float3(
            sp * std::cos(theta),
            std::cos(phi),
            sp * std::sin(theta)));

        float3 center = dir * radius;

        // Build a small triangle around the center, facing inward toward origin.
        float3 tangent = normalize(float3(-dir.z, 0.0f, dir.x));
        if (length(tangent) < 0.001f)
        {
            tangent = float3(1.0f, 0.0f, 0.0f);
        }
        float3 bitangent = normalize(float3(
            dir.y * tangent.z - dir.z * tangent.y,
            dir.z * tangent.x - dir.x * tangent.z,
            dir.x * tangent.y - dir.y * tangent.x));

        float size = 0.2f + 0.3f * u01(rng);
        float3 v0 = center + tangent * size;
        float3 v1 = center + bitangent * size * 0.8f;
        float3 v2 = center - tangent * size * 0.6f - bitangent * size * 0.5f;

        float3 geom_center = (v0 + v1 + v2) * (1.0f / 3.0f);
        float3 edge0 = v1 - v0;
        float3 edge1 = v2 - v0;
        float3 n = normalize(float3(
            edge0.y * edge1.z - edge0.z * edge1.y,
            edge0.z * edge1.x - edge0.x * edge1.z,
            edge0.x * edge1.y - edge0.y * edge1.x));

        // Face toward origin.
        if (dot(n, -geom_center) < 0.0f)
        {
            n = -n;
        }

        float area = 0.5f * length(float3(
            edge0.y * edge1.z - edge0.z * edge1.y,
            edge0.z * edge1.x - edge0.x * edge1.z,
            edge0.x * edge1.y - edge0.y * edge1.x));

        // Random warm/cool light colors with varying intensity.
        float r = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 1.7f);
        float g = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 2.3f + 1.0f);
        float b = 0.5f + 0.5f * std::sin(static_cast<float>(i) * 3.1f + 2.0f);

        EmissiveTriangle tri;
        tri.center = geom_center;
        tri.normal = n;
        tri.area = std::max(area, 1e-6f);
        tri.radiance = float3(r, g, b) * (2.0f + 3.0f * std::sin(static_cast<float>(i) * 0.5f + 1.0f));
        tri.target_value = 0.0f;
        scene.push_back(tri);
    }

    return scene;
}

// Target function p_hat(l) = L_e * cos(theta_l) / distance^2
// This is the unnormalized importance we would like more samples from.
inline float evaluate_target(const float3& shading_point, const float3& shading_normal,
    const EmissiveTriangle& light)
{
    float3 L = light.center - shading_point;
    float dist2 = dot(L, L);
    float dist = std::sqrt(dist2);
    float3 Ln = L * (1.0f / dist);

    float cos_theta = std::max(0.0f, dot(shading_normal, Ln));
    float cos_light = std::max(0.0f, dot(light.normal, -Ln));

    float luminance = 0.2126f * light.radiance.x + 0.7152f * light.radiance.y + 0.0722f * light.radiance.z;
    return luminance * cos_theta * cos_light / std::max(dist2, 0.01f);
}

// ============================================================================
// Demo 1: Classic WRS over a stream of light samples.
// ============================================================================
void demo_wrs(std::mt19937& rng, const std::vector<EmissiveTriangle>& scene,
    const float3& shading_point, const float3& shading_normal)
{
    printf("\n=== Demo 1: Weighted Reservoir Sampling ===\n");

    Reservoir r;
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);

    const uint32_t N = 1024;
    for (uint32_t i = 0; i < N; ++i)
    {
        uint32_t idx = static_cast<uint32_t>(rng() % scene.size());
        float w = evaluate_target(shading_point, shading_normal, scene[idx]);
        r.update(idx, w, u01(rng));
    }

    r.finalize(evaluate_target(shading_point, shading_normal, scene[r.y]));

    printf("Stream length   : %u\n", N);
    printf("Selected sample : %u\n", r.y);
    printf("w_sum           : %.4f\n", r.w_sum);
    printf("M               : %u\n", r.M);
    printf("W (unbiased)    : %.4f\n", r.W);
    printf("p_hat(y)        : %.4f\n", evaluate_target(shading_point, shading_normal, scene[r.y]));
    printf("Estimated radiance contribution = W * p_hat(y) = %.4f\n",
        r.W * evaluate_target(shading_point, shading_normal, scene[r.y]));
}

// ============================================================================
// Demo 2: Temporal reuse — combine current-frame reservoir with last frame's.
// ============================================================================
void demo_temporal_reuse(std::mt19937& rng, const std::vector<EmissiveTriangle>& scene,
    const float3& shading_point, const float3& shading_normal)
{
    printf("\n=== Demo 2: Temporal Reuse ===\n");

    std::uniform_real_distribution<float> u01(0.0f, 1.0f);

    // Previous frame reservoir (from same pixel, slightly different shading).
    Reservoir prev;
    const uint32_t prev_samples = 512;
    for (uint32_t i = 0; i < prev_samples; ++i)
    {
        uint32_t idx = static_cast<uint32_t>(rng() % scene.size());
        float w = evaluate_target(shading_point, shading_normal, scene[idx]);
        prev.update(idx, w, u01(rng));
    }
    prev.finalize(evaluate_target(shading_point, shading_normal, scene[prev.y]));

    // Current frame reservoir.
    Reservoir current;
    const uint32_t cur_samples = 32;
    for (uint32_t i = 0; i < cur_samples; ++i)
    {
        uint32_t idx = static_cast<uint32_t>(rng() % scene.size());
        float w = evaluate_target(shading_point, shading_normal, scene[idx]);
        current.update(idx, w, u01(rng));
    }
    current.finalize(evaluate_target(shading_point, shading_normal, scene[current.y]));

    printf("Current M=%u, W=%.4f, selected=%u\n", current.M, current.W, current.y);
    printf("Prev    M=%u, W=%.4f, selected=%u\n", prev.M, prev.W, prev.y);

    // Combine: canonical ReSTIR temporal reuse.
    float p_hat_prev = evaluate_target(shading_point, shading_normal, scene[prev.y]);
    current.combine(prev, p_hat_prev, u01(rng));
    current.finalize(evaluate_target(shading_point, shading_normal, scene[current.y]));

    printf("After temporal combine M=%u, W=%.4f, selected=%u\n",
        current.M, current.W, current.y);
}

// ============================================================================
// Demo 3: Spatial reuse — merge reservoirs from neighbor pixels.
// ============================================================================
void demo_spatial_reuse(std::mt19937& rng, const std::vector<EmissiveTriangle>& scene,
    const float3& shading_point, const float3& shading_normal)
{
    printf("\n=== Demo 3: Spatial Reuse ===\n");

    std::uniform_real_distribution<float> u01(0.0f, 1.0f);

    const uint32_t neighbor_count = 4;
    Reservoir neighbors[neighbor_count];
    for (uint32_t n = 0; n < neighbor_count; ++n)
    {
        // Slightly offset normal to simulate neighbor pixels.
        float3 neighbor_normal = normalize(shading_normal + sample_hemisphere_cosine(rng) * 0.1f);

        for (uint32_t i = 0; i < 64; ++i)
        {
            uint32_t idx = static_cast<uint32_t>(rng() % scene.size());
            float w = evaluate_target(shading_point, neighbor_normal, scene[idx]);
            neighbors[n].update(idx, w, u01(rng));
        }
        neighbors[n].finalize(evaluate_target(shading_point, neighbor_normal, scene[neighbors[n].y]));
    }

    // Center pixel reservoir.
    Reservoir center;
    for (uint32_t i = 0; i < 32; ++i)
    {
        uint32_t idx = static_cast<uint32_t>(rng() % scene.size());
        float w = evaluate_target(shading_point, shading_normal, scene[idx]);
        center.update(idx, w, u01(rng));
    }
    center.finalize(evaluate_target(shading_point, shading_normal, scene[center.y]));

    printf("Center before spatial: M=%u, W=%.4f, selected=%u\n", center.M, center.W, center.y);

    for (uint32_t n = 0; n < neighbor_count; ++n)
    {
        float p_hat_neighbor = evaluate_target(shading_point, shading_normal, scene[neighbors[n].y]);
        center.combine(neighbors[n], p_hat_neighbor, u01(rng));
    }
    center.finalize(evaluate_target(shading_point, shading_normal, scene[center.y]));

    printf("Center after spatial : M=%u, W=%.4f, selected=%u\n", center.M, center.W, center.y);
}

// ============================================================================
// Entry point
// ============================================================================
int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    printf("ReSTIR_Kimi standalone runner\n");
    printf("Demonstrates reservoir sampling without the RealEngine runtime.\n");

    std::mt19937 rng(42);

    const uint32_t light_count = 64;
    const float radius = 5.0f;
    auto scene = build_scene(rng, light_count, radius);

    float3 shading_point(0.0f, 0.0f, 0.0f);
    float3 shading_normal = normalize(float3(0.2f, 0.9f, 0.1f));

    demo_wrs(rng, scene, shading_point, shading_normal);
    demo_temporal_reuse(rng, scene, shading_point, shading_normal);
    demo_spatial_reuse(rng, scene, shading_point, shading_normal);

    printf("\nDone.\n");
    return 0;
}
