#pragma once

#include "world.h"

#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <cstring>
#include <thread>
#include <atomic>

struct RTAABB {
    glm::vec3 bmin = glm::vec3(std::numeric_limits<float>::max());
    glm::vec3 bmax = glm::vec3(-std::numeric_limits<float>::max());

    void expand(const glm::vec3& p) {
        bmin = glm::min(bmin, p);
        bmax = glm::max(bmax, p);
    }

    void expand(const RTAABB& o) {
        bmin = glm::min(bmin, o.bmin);
        bmax = glm::max(bmax, o.bmax);
    }

    glm::vec3 centroid() const {
        return 0.5f * (bmin + bmax);
    }

    int longestAxis() const {
        glm::vec3 ext = bmax - bmin;
        if (ext.x >= ext.y && ext.x >= ext.z) return 0;
        if (ext.y >= ext.z) return 1;
        return 2;
    }
};

struct RTPrimitive {
    enum Type { BOX, SPHERE } type = BOX;
    glm::vec3 center = glm::vec3(0.0f);
    glm::vec3 size = glm::vec3(1.0f);
    float radius = 1.0f;
    glm::vec3 color = glm::vec3(1.0f);
    float emissive = 0.0f;
    float reflective = 0.0f;
    int textureType = -1;
    glm::vec2 uvScale = glm::vec2(1.0f);
    RTAABB bounds;
};

struct BVHNode {
    RTAABB box;
    int left = -1;
    int right = -1;
    int start = 0;
    int count = 0;
};

struct RayHit {
    float t = std::numeric_limits<float>::max();
    glm::vec3 pos = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec2 uv = glm::vec2(0.0f);
    int primIndex = -1;
};

struct RayTracer {
    static constexpr float RT_PI = 3.14159265359f;

    int width = 400;
    int height = 300;
    std::vector<float> accumBuffer;
    std::vector<float> colorBuffer;
    int sampleCount = 0;
    uint32_t frameCounter = 0;

    glm::mat4 lastView = glm::mat4(0.0f);
    glm::mat4 lastProj = glm::mat4(0.0f);

    std::vector<RTPrimitive> primitives;
    std::vector<BVHNode> bvhNodes;

    void initialize(int w, int h) {
        width = w;
        height = h;
        accumBuffer.assign(size_t(width) * size_t(height) * 3, 0.0f);
        colorBuffer.assign(size_t(width) * size_t(height) * 3, 0.0f);
        sampleCount = 0;
    }

    void resetAccumulation() {
        sampleCount = 0;
        std::fill(accumBuffer.begin(), accumBuffer.end(), 0.0f);
    }

    static inline uint32_t pcgHash(uint32_t& state) {
        state = state * 747796405u + 2891336453u;
        uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
        return (word >> 22u) ^ word;
    }

    static inline float rand01(uint32_t& state) {
        return float(pcgHash(state) & 0x00FFFFFFu) / float(0x01000000u);
    }

    static inline void buildOrthonormalBasis(const glm::vec3& n, glm::vec3& t, glm::vec3& b) {
        glm::vec3 up = (std::fabs(n.y) < 0.99f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        t = glm::normalize(glm::cross(up, n));
        b = glm::cross(n, t);
    }

    static inline glm::vec3 sampleCosineHemisphere(const glm::vec3& n, uint32_t& rng) {
        float r1 = rand01(rng);
        float r2 = rand01(rng);
        float phi = 2.0f * RT_PI * r1;
        float r = std::sqrt(r2);
        float x = r * std::cos(phi);
        float y = r * std::sin(phi);
        float z = std::sqrt(std::max(0.0f, 1.0f - r2));

        glm::vec3 t, b;
        buildOrthonormalBasis(n, t, b);
        return glm::normalize(t * x + b * y + n * z);
    }

    static inline glm::vec3 sampleConeDirection(const glm::vec3& axis, float tanHalfAngle, uint32_t& rng) {
        float r1 = rand01(rng);
        float r2 = rand01(rng);
        float phi = 2.0f * RT_PI * r1;
        float rad = tanHalfAngle * std::sqrt(r2);

        glm::vec3 t, b;
        buildOrthonormalBasis(axis, t, b);
        return glm::normalize(axis + t * (rad * std::cos(phi)) + b * (rad * std::sin(phi)));
    }

    static glm::vec3 evalSky(const glm::vec3& dir, const glm::vec3& lightDir) {
        float t = glm::clamp(dir.y, 0.0f, 1.0f);
        glm::vec3 horizon(0.18f, 0.24f, 0.34f);
        glm::vec3 zenith(0.03f, 0.06f, 0.14f);
        glm::vec3 sky = glm::mix(horizon, zenith, std::pow(t, 0.55f));

        float sunAmt = std::max(glm::dot(glm::normalize(dir), glm::normalize(lightDir)), 0.0f);
        sky += glm::vec3(1.0f, 0.78f, 0.52f) * std::pow(sunAmt, 96.0f) * 2.4f;
        sky += glm::vec3(0.95f, 0.60f, 0.35f) * std::pow(sunAmt, 12.0f) * 0.25f;
        return sky;
    }

    static void sampleProceduralTexture(int kind, const glm::vec2& uv, glm::vec3& outRGB, float& outEmissiveAlpha) {
        float u = uv.x - std::floor(uv.x);
        float v = uv.y - std::floor(uv.y);
        int x = std::min(255, std::max(0, int(u * 256.0f)));
        int y = std::min(255, std::max(0, int(v * 256.0f)));

        if (kind == 0) {
            bool border = (x % 64 < 3) || (y % 64 < 3);
            int tileHash = ((x / 64) * 37 + (y / 64) * 17) & 15;
            int base = border ? 45 : (115 + tileHash * 2);
            int grain = ((x * 13 ^ y * 29) & 15) - 7;
            int c = glm::clamp(base + grain, 20, 220);
            outRGB = glm::vec3(
                float(c) / 255.0f,
                float(glm::clamp(c + 4, 20, 230)) / 255.0f,
                float(glm::clamp(c + 12, 20, 240)) / 255.0f
            );
            outEmissiveAlpha = 0.0f;
        } else {
            bool winX = (x % 32 >= 6 && x % 32 <= 25);
            bool winY = (y % 48 >= 10 && y % 48 <= 34);
            int cellHash = ((x / 32) * 73 + (y / 48) * 151) & 7;
            if (winX && winY && cellHash < 3) {
                outRGB = glm::vec3(210.0f / 255.0f, 235.0f / 255.0f, 1.0f);
                outEmissiveAlpha = 1.0f;
            } else if (winX && winY) {
                outRGB = glm::vec3(45.0f / 255.0f, 60.0f / 255.0f, 78.0f / 255.0f);
                outEmissiveAlpha = 0.0f;
            } else {
                int seam = (y % 48 < 3) ? -25 : 0;
                int base = 135 + seam + (((x * 7 ^ y * 11) & 15) - 7);
                int c = glm::clamp(base, 40, 200);
                outRGB = glm::vec3(
                    float(c) / 255.0f,
                    float(c) / 255.0f,
                    float(glm::clamp(c + 8, 40, 210)) / 255.0f
                );
                outEmissiveAlpha = 0.0f;
            }
        }
    }

    int buildBVHNode(int start, int count) {
        int nodeIdx = int(bvhNodes.size());
        bvhNodes.push_back(BVHNode{});

        RTAABB nodeBox;
        RTAABB centroidBox;
        for (int i = start; i < start + count; ++i) {
            nodeBox.expand(primitives[i].bounds);
            centroidBox.expand(primitives[i].bounds.centroid());
        }
        bvhNodes[nodeIdx].box = nodeBox;

        if (count <= 4) {
            bvhNodes[nodeIdx].start = start;
            bvhNodes[nodeIdx].count = count;
            return nodeIdx;
        }

        int axis = centroidBox.longestAxis();
        int mid = start + count / 2;
        std::nth_element(
            primitives.begin() + start,
            primitives.begin() + mid,
            primitives.begin() + start + count,
            [axis](const RTPrimitive& a, const RTPrimitive& b) {
                return a.bounds.centroid()[axis] < b.bounds.centroid()[axis];
            }
        );

        int leftIdx = buildBVHNode(start, mid - start);
        int rightIdx = buildBVHNode(mid, start + count - mid);
        bvhNodes[nodeIdx].left = leftIdx;
        bvhNodes[nodeIdx].right = rightIdx;
        return nodeIdx;
    }

    void buildScene(const InfiniteWorld& world, const glm::vec3& camPos) {
        primitives.clear();
        bvhNodes.clear();

        for (const Chunk* ch : world.activeChunks) {
            for (const auto& obj : ch->objects) {
                RTPrimitive p;
                p.center = obj.center;
                p.size = obj.size;
                p.color = obj.color;
                p.emissive = obj.emissive;
                p.reflective = obj.reflective;
                p.textureType = obj.textureType;
                p.uvScale = obj.uvScale;

                if (obj.shape == WorldObject::BOX) {
                    p.type = RTPrimitive::BOX;
                    glm::vec3 half = obj.size * 0.5f;
                    p.bounds.bmin = obj.center - half;
                    p.bounds.bmax = obj.center + half;
                } else {
                    p.type = RTPrimitive::SPHERE;
                    p.radius = obj.size.x;
                    p.bounds.bmin = obj.center - glm::vec3(p.radius);
                    p.bounds.bmax = obj.center + glm::vec3(p.radius);
                }
                primitives.push_back(p);
            }

            if (ch->hasRunner && world.bot.loaded && !world.bot.skinObjects.empty()) {
                if (glm::length(ch->runnerOrigin - camPos) < 48.0f) {
                    glm::mat4 botModel = glm::translate(glm::mat4(1.0f), ch->runnerOrigin) *
                                         glm::scale(glm::mat4(1.0f), glm::vec3(0.012f));
                    const auto& joints = world.bot.skinObjects[0].globalJointTransforms;
                    for (size_t j = 0; j < joints.size(); ++j) {
                        glm::vec3 jPos = glm::vec3(botModel * joints[j] * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
                        if (glm::length(jPos - ch->runnerOrigin) > 3.2f) continue;

                        RTPrimitive sp;
                        sp.type = RTPrimitive::SPHERE;
                        sp.center = jPos;
                        sp.radius = 0.045f;
                        sp.color = glm::vec3(0.88f, 0.90f, 0.94f);
                        sp.reflective = 0.25f;
                        sp.bounds.bmin = sp.center - glm::vec3(sp.radius);
                        sp.bounds.bmax = sp.center + glm::vec3(sp.radius);
                        primitives.push_back(sp);
                    }
                }
            }
        }

        if (!primitives.empty()) {
            bvhNodes.reserve(primitives.size() * 2);
            buildBVHNode(0, int(primitives.size()));
        }
    }

    static bool intersectAABB(const RTAABB& box, const glm::vec3& orig, const glm::vec3& invDir, float tMin, float tMax) {
        for (int a = 0; a < 3; ++a) {
            float t0 = (box.bmin[a] - orig[a]) * invDir[a];
            float t1 = (box.bmax[a] - orig[a]) * invDir[a];
            if (invDir[a] < 0.0f) std::swap(t0, t1);
            tMin = std::max(tMin, t0);
            tMax = std::min(tMax, t1);
            if (tMax < tMin) return false;
        }
        return true;
    }

    static bool intersectPrimitive(const RTPrimitive& p, const glm::vec3& orig, const glm::vec3& dir,
                                   const glm::vec3& invDir, float tMin, float tMax, RayHit& hit) {
        if (p.type == RTPrimitive::BOX) {
            float tNear = tMin;
            float tFar = tMax;
            int hitAxis = -1;
            float hitSign = 1.0f;

            for (int a = 0; a < 3; ++a) {
                float t0 = (p.bounds.bmin[a] - orig[a]) * invDir[a];
                float t1 = (p.bounds.bmax[a] - orig[a]) * invDir[a];
                float sign = -1.0f;
                if (t0 > t1) {
                    std::swap(t0, t1);
                    sign = 1.0f;
                }
                if (t0 > tNear) {
                    tNear = t0;
                    hitAxis = a;
                    hitSign = sign;
                }
                tFar = std::min(tFar, t1);
                if (tNear > tFar) return false;
            }

            if (hitAxis < 0 || tNear < tMin || tNear > tMax) return false;
            hit.t = tNear;
            hit.pos = orig + dir * tNear;
            hit.normal = glm::vec3(0.0f);
            hit.normal[hitAxis] = hitSign;

            glm::vec3 lp = (hit.pos - p.center) / p.size + glm::vec3(0.5f);
            if (hitAxis == 2)      hit.uv = glm::vec2(hitSign > 0.0f ? lp.x : (1.0f - lp.x), lp.y);
            else if (hitAxis == 0) hit.uv = glm::vec2(hitSign < 0.0f ? lp.z : (1.0f - lp.z), lp.y);
            else                   hit.uv = glm::vec2(lp.x, hitSign > 0.0f ? (1.0f - lp.z) : lp.z);
            hit.uv *= p.uvScale;
            return true;
        } else {
            glm::vec3 oc = orig - p.center;
            float b = glm::dot(oc, dir);
            float c = glm::dot(oc, oc) - p.radius * p.radius;
            float disc = b * b - c;
            if (disc < 0.0f) return false;
            float sq = std::sqrt(disc);
            float root = -b - sq;
            if (root < tMin || root > tMax) {
                root = -b + sq;
                if (root < tMin || root > tMax) return false;
            }
            hit.t = root;
            hit.pos = orig + dir * root;
            hit.normal = glm::normalize(hit.pos - p.center);
            hit.uv = glm::vec2(0.0f);
            return true;
        }
    }

    bool traceClosest(const glm::vec3& orig, const glm::vec3& dir, float tMin, float tMax, RayHit& bestHit) const {
        if (bvhNodes.empty()) return false;
        glm::vec3 invDir(
            std::fabs(dir.x) > 1e-8f ? 1.0f / dir.x : 1e8f,
            std::fabs(dir.y) > 1e-8f ? 1.0f / dir.y : 1e8f,
            std::fabs(dir.z) > 1e-8f ? 1.0f / dir.z : 1e8f
        );

        int stack[64];
        int sp = 0;
        stack[sp++] = 0;
        bool found = false;
        bestHit.t = tMax;

        while (sp > 0) {
            const BVHNode& node = bvhNodes[stack[--sp]];
            if (!intersectAABB(node.box, orig, invDir, tMin, bestHit.t)) continue;

            if (node.count > 0) {
                for (int i = node.start; i < node.start + node.count; ++i) {
                    RayHit cand;
                    if (intersectPrimitive(primitives[i], orig, dir, invDir, tMin, bestHit.t, cand)) {
                        bestHit = cand;
                        bestHit.primIndex = i;
                        found = true;
                    }
                }
            } else {
                if (node.left >= 0)  stack[sp++] = node.left;
                if (node.right >= 0) stack[sp++] = node.right;
            }
        }
        return found;
    }

    bool traceShadow(const glm::vec3& orig, const glm::vec3& dir, float tMin, float tMax) const {
        if (bvhNodes.empty()) return false;
        glm::vec3 invDir(
            std::fabs(dir.x) > 1e-8f ? 1.0f / dir.x : 1e8f,
            std::fabs(dir.y) > 1e-8f ? 1.0f / dir.y : 1e8f,
            std::fabs(dir.z) > 1e-8f ? 1.0f / dir.z : 1e8f
        );

        int stack[64];
        int sp = 0;
        stack[sp++] = 0;

        while (sp > 0) {
            const BVHNode& node = bvhNodes[stack[--sp]];
            if (!intersectAABB(node.box, orig, invDir, tMin, tMax)) continue;

            if (node.count > 0) {
                for (int i = node.start; i < node.start + node.count; ++i) {
                    RayHit tmp;
                    if (intersectPrimitive(primitives[i], orig, dir, invDir, tMin, tMax, tmp)) {
                        return true;
                    }
                }
            } else {
                if (node.left >= 0)  stack[sp++] = node.left;
                if (node.right >= 0) stack[sp++] = node.right;
            }
        }
        return false;
    }

    glm::vec3 evaluateSurface(const RayHit& hit, const glm::vec3& dir,
                              const glm::vec3& lightDir, const glm::vec3& lightColor,
                              uint32_t& rng, bool doSoftShadow) const {
        const RTPrimitive& prim = primitives[hit.primIndex];
        glm::vec3 albedo = prim.color;
        float emissive = prim.emissive;

        if (prim.textureType >= 0) {
            glm::vec3 texRGB;
            float texEmissive = 0.0f;
            sampleProceduralTexture(prim.textureType, hit.uv, texRGB, texEmissive);
            albedo *= texRGB;
            emissive += texEmissive * 1.6f;
        }

        glm::vec3 L = glm::normalize(lightDir);
        glm::vec3 V = -dir;
        glm::vec3 H = glm::normalize(L + V);

        // Area-light soft shadows jittered across a sun disk cone
        float shadowVisibility = 1.0f;
        float diff = std::max(glm::dot(hit.normal, L), 0.0f);
        if (diff > 0.0f) {
            glm::vec3 shadowOrigin = hit.pos + hit.normal * 0.015f;
            if (doSoftShadow) {
                int shadowSamples = 2;
                int unoccluded = 0;
                for (int s = 0; s < shadowSamples; ++s) {
                    glm::vec3 jitterL = sampleConeDirection(L, 0.055f, rng);
                    if (!traceShadow(shadowOrigin, jitterL, 0.002f, 120.0f)) {
                        unoccluded++;
                    }
                }
                shadowVisibility = float(unoccluded) / float(shadowSamples);
            } else {
                shadowVisibility = traceShadow(shadowOrigin, L, 0.002f, 120.0f) ? 0.0f : 1.0f;
            }
        }

        float specPow = glm::mix(24.0f, 128.0f, prim.reflective);
        float spec = std::pow(std::max(glm::dot(hit.normal, H), 0.0f), specPow) * glm::mix(0.25f, 1.2f, prim.reflective);

        glm::vec3 direct = (albedo * diff + glm::vec3(spec)) * lightColor * shadowVisibility;
        glm::vec3 emitted = albedo * emissive * 1.8f;
        return direct + emitted;
    }

    glm::vec3 traceRay(const glm::vec3& orig, const glm::vec3& dir,
                       const glm::vec3& lightDir, const glm::vec3& lightColor,
                       int depth, uint32_t& rng) const {
        RayHit hit;
        if (!traceClosest(orig, dir, 0.002f, 180.0f, hit)) {
            return evalSky(dir, lightDir);
        }

        const RTPrimitive& prim = primitives[hit.primIndex];
        glm::vec3 albedo = prim.color;
        if (prim.textureType >= 0) {
            glm::vec3 texRGB;
            float unusedAlpha = 0.0f;
            sampleProceduralTexture(prim.textureType, hit.uv, texRGB, unusedAlpha);
            albedo *= texRGB;
        }

        glm::vec3 color = evaluateSurface(hit, dir, lightDir, lightColor, rng, depth == 0);

        // One-bounce cosine-weighted diffuse GI for sky visibility and colored indirect bounce
        if (depth == 0 && prim.reflective < 0.8f) {
            glm::vec3 giDir = sampleCosineHemisphere(hit.normal, rng);
            RayHit giHit;
            glm::vec3 indirectRadiance;
            if (traceClosest(hit.pos + hit.normal * 0.015f, giDir, 0.002f, 45.0f, giHit)) {
                indirectRadiance = evaluateSurface(giHit, giDir, lightDir, lightColor, rng, false) * 0.85f;
                indirectRadiance += glm::vec3(0.08f, 0.10f, 0.14f);
            } else {
                indirectRadiance = evalSky(giDir, lightDir) * 0.95f;
            }
            color += albedo * indirectRadiance * 0.72f;
        } else {
            color += glm::vec3(0.20f, 0.24f, 0.32f) * albedo;
        }

        // Recursive specular reflections on mirror and glossy surfaces
        if (prim.reflective > 0.1f && depth < 3) {
            glm::vec3 reflDir = glm::reflect(dir, hit.normal);
            glm::vec3 reflCol = traceRay(hit.pos + hit.normal * 0.015f, reflDir, lightDir, lightColor, depth + 1, rng);
            float weight = (prim.reflective > 0.5f) ? 0.90f : (prim.reflective * 0.50f);
            color = glm::mix(color, reflCol * albedo, weight);
        }

        if (depth == 0) {
            float fogFactor = 1.0f - std::exp(-std::pow(hit.t * 0.0195f, 2.0f));
            glm::vec2 xz(dir.x, dir.z);
            glm::vec3 horizDir = (glm::length(xz) > 0.001f)
                ? glm::normalize(glm::vec3(dir.x, 0.0f, dir.z))
                : glm::vec3(0.0f, 0.0f, -1.0f);
            glm::vec3 fogColor = evalSky(horizDir, lightDir);
            color = glm::mix(color, fogColor, glm::clamp(fogFactor, 0.0f, 1.0f));
        }

        return color;
    }

    void render(const InfiniteWorld& world,
                const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                const glm::vec3& lightDir, const glm::vec3& lightColor,
                bool allowAccumulation) {
        bool cameraChanged = (std::memcmp(glm::value_ptr(view), glm::value_ptr(lastView), sizeof(glm::mat4)) != 0) ||
                             (std::memcmp(glm::value_ptr(proj), glm::value_ptr(lastProj), sizeof(glm::mat4)) != 0);

        if (!allowAccumulation || cameraChanged) {
            resetAccumulation();
            lastView = view;
            lastProj = proj;
        }

        // Cap progressive accumulation once converged
        if (allowAccumulation && sampleCount >= 64) {
            return;
        }

        // Rebuild BVH when moving, animating, or starting a fresh accumulation
        if (!allowAccumulation || sampleCount == 0) {
            buildScene(world, camPos);
        }

        glm::mat4 invView = glm::inverse(view);
        glm::mat4 invProj = glm::inverse(proj);
        glm::mat3 invViewRot = glm::mat3(invView);

        sampleCount++;
        frameCounter++;
        float invSamples = 1.0f / float(sampleCount);

        std::atomic<int> nextRow(0);
        unsigned int numThreads = std::max(1u, std::thread::hardware_concurrency());
        std::vector<std::thread> workers;
        workers.reserve(numThreads);

        auto workerFn = [&]() {
            while (true) {
                int yStart = nextRow.fetch_add(4);
                if (yStart >= height) break;
                int yEnd = std::min(yStart + 4, height);

                for (int y = yStart; y < yEnd; ++y) {
                    for (int x = 0; x < width; ++x) {
                        uint32_t rng = uint32_t(x * 1973 + y * 9277 + frameCounter * 26699) | 1u;
                        float jx = allowAccumulation ? rand01(rng) : 0.5f;
                        float jy = allowAccumulation ? rand01(rng) : 0.5f;

                        float u = (float(x) + jx) / float(width);
                        float v = (float(y) + jy) / float(height);
                        glm::vec4 clipPos(u * 2.0f - 1.0f, v * 2.0f - 1.0f, 1.0f, 1.0f);
                        glm::vec4 viewRay = invProj * clipPos;
                        viewRay /= viewRay.w;
                        glm::vec3 rayDir = glm::normalize(invViewRot * glm::vec3(viewRay));

                        glm::vec3 col = traceRay(camPos, rayDir, lightDir, lightColor, 0, rng);
                        col = glm::min(col, glm::vec3(12.0f)); // Clamp extreme fireflies

                        size_t idx = (size_t(y) * size_t(width) + size_t(x)) * 3;
                        if (sampleCount == 1) {
                            accumBuffer[idx + 0] = col.r;
                            accumBuffer[idx + 1] = col.g;
                            accumBuffer[idx + 2] = col.b;
                        } else {
                            accumBuffer[idx + 0] += col.r;
                            accumBuffer[idx + 1] += col.g;
                            accumBuffer[idx + 2] += col.b;
                        }
                        colorBuffer[idx + 0] = accumBuffer[idx + 0] * invSamples;
                        colorBuffer[idx + 1] = accumBuffer[idx + 1] * invSamples;
                        colorBuffer[idx + 2] = accumBuffer[idx + 2] * invSamples;
                    }
                }
            }
        };

        for (unsigned int t = 0; t < numThreads; ++t) {
            workers.emplace_back(workerFn);
        }
        for (auto& w : workers) {
            w.join();
        }
    }

    const float* getBuffer() const { return colorBuffer.data(); }
};
