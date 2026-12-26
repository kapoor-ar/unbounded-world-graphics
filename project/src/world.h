#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <tiny_gltf.h>

#include <vector>
#include <map>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <cstring>

#define BUFFER_OFFSET(i) ((char *)NULL + (i))

struct MeshBuffers {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;

    void createCube() {
        float v[] = {
            // Front (+Z)
            -0.5f,-0.5f, 0.5f,  0, 0, 1,  0,0,   0.5f,-0.5f, 0.5f,  0, 0, 1,  1,0,
             0.5f, 0.5f, 0.5f,  0, 0, 1,  1,1,  -0.5f, 0.5f, 0.5f,  0, 0, 1,  0,1,
            // Back (-Z)
             0.5f,-0.5f,-0.5f,  0, 0,-1,  0,0,  -0.5f,-0.5f,-0.5f,  0, 0,-1,  1,0,
            -0.5f, 0.5f,-0.5f,  0, 0,-1,  1,1,   0.5f, 0.5f,-0.5f,  0, 0,-1,  0,1,
            // Left (-X)
            -0.5f,-0.5f,-0.5f, -1, 0, 0,  0,0,  -0.5f,-0.5f, 0.5f, -1, 0, 0,  1,0,
            -0.5f, 0.5f, 0.5f, -1, 0, 0,  1,1,  -0.5f, 0.5f,-0.5f, -1, 0, 0,  0,1,
            // Right (+X)
             0.5f,-0.5f, 0.5f,  1, 0, 0,  0,0,   0.5f,-0.5f,-0.5f,  1, 0, 0,  1,0,
             0.5f, 0.5f,-0.5f,  1, 0, 0,  1,1,   0.5f, 0.5f, 0.5f,  1, 0, 0,  0,1,
            // Top (+Y)
            -0.5f, 0.5f, 0.5f,  0, 1, 0,  0,0,   0.5f, 0.5f, 0.5f,  0, 1, 0,  1,0,
             0.5f, 0.5f,-0.5f,  0, 1, 0,  1,1,  -0.5f, 0.5f,-0.5f,  0, 1, 0,  0,1,
            // Bottom (-Y)
            -0.5f,-0.5f,-0.5f,  0,-1, 0,  0,0,   0.5f,-0.5f,-0.5f,  0,-1, 0,  1,0,
             0.5f,-0.5f, 0.5f,  0,-1, 0,  1,1,  -0.5f,-0.5f, 0.5f,  0,-1, 0,  0,1
        };
        unsigned int idx[] = {
             0, 1, 2,  2, 3, 0,   4, 5, 6,  6, 7, 4,
             8, 9,10, 10,11, 8,  12,13,14, 14,15,12,
            16,17,18, 18,19,16,  20,21,22, 22,23,20
        };
        indexCount = 36;
        upload(v, sizeof(v), idx, sizeof(idx));
    }

    void createSphere(int stacks = 18, int sectors = 28) {
        std::vector<float> verts;
        std::vector<unsigned int> idx;
        const float PI = 3.14159265359f;
        for (int i = 0; i <= stacks; ++i) {
            float phi = PI * 0.5f - i * (PI / stacks);
            float y = std::sin(phi);
            float r = std::cos(phi);
            for (int j = 0; j <= sectors; ++j) {
                float theta = j * (2.0f * PI / sectors);
                float x = r * std::cos(theta);
                float z = r * std::sin(theta);
                verts.insert(verts.end(), { x, y, z, x, y, z, (float)j / sectors, (float)i / stacks });
            }
        }
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < sectors; ++j) {
                unsigned int k1 = i * (sectors + 1) + j;
                unsigned int k2 = k1 + sectors + 1;
                idx.insert(idx.end(), { k1, k2, k1 + 1, k1 + 1, k2, k2 + 1 });
            }
        }
        indexCount = static_cast<GLsizei>(idx.size());
        upload(verts.data(), verts.size() * sizeof(float), idx.data(), idx.size() * sizeof(unsigned int));
    }

    void upload(const float* v, size_t vBytes, const unsigned int* idx, size_t iBytes) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vBytes, v, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, iBytes, idx, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glBindVertexArray(0);
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
};

inline GLuint createProceduralTexture(int kind) {
    const int W = 256, H = 256;
    std::vector<unsigned char> data(W * H * 4);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            int idx = (y * W + x) * 4;
            if (kind == 0) {
                bool border = (x % 64 < 3) || (y % 64 < 3);
                int tileHash = ((x / 64) * 37 + (y / 64) * 17) & 15;
                int base = border ? 45 : (115 + tileHash * 2);
                int grain = ((x * 13 ^ y * 29) & 15) - 7;
                unsigned char c = (unsigned char)glm::clamp(base + grain, 20, 220);
                data[idx + 0] = c;
                data[idx + 1] = (unsigned char)glm::clamp(c + 4, 20, 230);
                data[idx + 2] = (unsigned char)glm::clamp(c + 12, 20, 240);
                data[idx + 3] = 0;
            } else {
                bool winX = (x % 32 >= 6 && x % 32 <= 25);
                bool winY = (y % 48 >= 10 && y % 48 <= 34);
                int cellHash = ((x / 32) * 73 + (y / 48) * 151) & 7;
                if (winX && winY && cellHash < 3) {
                    data[idx + 0] = 210;
                    data[idx + 1] = 235;
                    data[idx + 2] = 255;
                    data[idx + 3] = 255;
                } else if (winX && winY) {
                    data[idx + 0] = 45;
                    data[idx + 1] = 60;
                    data[idx + 2] = 78;
                    data[idx + 3] = 0;
                } else {
                    int seam = (y % 48 < 3) ? -25 : 0;
                    int base = 135 + seam + (((x * 7 ^ y * 11) & 15) - 7);
                    unsigned char c = (unsigned char)glm::clamp(base, 40, 200);
                    data[idx + 0] = c;
                    data[idx + 1] = c;
                    data[idx + 2] = (unsigned char)glm::clamp(c + 8, 40, 210);
                    data[idx + 3] = 0;
                }
            }
        }
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return tex;
}

struct SkinnedBot {
    tinygltf::Model model;
    bool loaded = false;

    struct PrimitiveObject {
        GLuint vao;
        std::map<int, GLuint> vbos;
    };
    std::vector<PrimitiveObject> primitiveObjects;

    struct SkinObject {
        std::vector<glm::mat4> inverseBindMatrices;
        std::vector<glm::mat4> globalJointTransforms;
        std::vector<glm::mat4> jointMatrices;
    };
    std::vector<SkinObject> skinObjects;

    struct SamplerObject {
        std::vector<float> input;
        std::vector<glm::vec4> output;
    };
    struct AnimationObject {
        std::vector<SamplerObject> samplers;
    };
    std::vector<AnimationObject> animationObjects;

    glm::mat4 getNodeTransform(const tinygltf::Node& node) const {
        glm::mat4 transform(1.0f);
        if (node.matrix.size() == 16) {
            transform = glm::make_mat4(node.matrix.data());
        } else {
            if (node.translation.size() == 3)
                transform = glm::translate(transform, glm::vec3(node.translation[0], node.translation[1], node.translation[2]));
            if (node.rotation.size() == 4) {
                glm::quat q(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]);
                transform *= glm::mat4_cast(q);
            }
            if (node.scale.size() == 3)
                transform = glm::scale(transform, glm::vec3(node.scale[0], node.scale[1], node.scale[2]));
        }
        return transform;
    }

    void computeGlobalNodeTransform(const std::vector<glm::mat4>& localTransforms,
                                    int nodeIndex, const glm::mat4& parentTransform,
                                    std::vector<glm::mat4>& globalTransforms) const {
        glm::mat4 curr = parentTransform * localTransforms[nodeIndex];
        globalTransforms[nodeIndex] = curr;
        for (int child : model.nodes[nodeIndex].children) {
            computeGlobalNodeTransform(localTransforms, child, curr, globalTransforms);
        }
    }

    int findKeyframeIndex(const std::vector<float>& times, float t) const {
        int left = 0, right = (int)times.size() - 1;
        while (left <= right) {
            int mid = (left + right) / 2;
            if (mid + 1 < (int)times.size() && times[mid] <= t && t < times[mid + 1]) return mid;
            if (times[mid] > t) right = mid - 1;
            else left = mid + 1;
        }
        return std::max(0, (int)times.size() - 2);
    }

    void bindMesh(tinygltf::Mesh& mesh) {
        std::map<int, GLuint> vbos;
        for (size_t i = 0; i < model.bufferViews.size(); ++i) {
            const auto& bv = model.bufferViews[i];
            if (bv.target == 0) continue;
            const auto& buf = model.buffers[bv.buffer];
            GLuint vbo;
            glGenBuffers(1, &vbo);
            glBindBuffer(bv.target, vbo);
            glBufferData(bv.target, bv.byteLength, &buf.data.at(0) + bv.byteOffset, GL_STATIC_DRAW);
            vbos[i] = vbo;
        }
        for (auto& primitive : mesh.primitives) {
            GLuint vao;
            glGenVertexArrays(1, &vao);
            glBindVertexArray(vao);
            for (auto& attrib : primitive.attributes) {
                const auto& acc = model.accessors[attrib.second];
                int stride = acc.ByteStride(model.bufferViews[acc.bufferView]);
                glBindBuffer(GL_ARRAY_BUFFER, vbos[acc.bufferView]);
                int size = (acc.type != TINYGLTF_TYPE_SCALAR) ? acc.type : 1;
                int vaa = -1;
                if (attrib.first == "POSITION") vaa = 0;
                else if (attrib.first == "NORMAL") vaa = 1;
                else if (attrib.first == "TEXCOORD_0") vaa = 2;
                else if (attrib.first == "JOINTS_0") vaa = 3;
                else if (attrib.first == "WEIGHTS_0") vaa = 4;
                if (vaa > -1) {
                    glEnableVertexAttribArray(vaa);
                    glVertexAttribPointer(vaa, size, acc.componentType,
                                          acc.normalized ? GL_TRUE : GL_FALSE,
                                          stride, BUFFER_OFFSET(acc.byteOffset));
                }
            }
            primitiveObjects.push_back({ vao, vbos });
            glBindVertexArray(0);
        }
    }

    void bindModelNodes(tinygltf::Node& node) {
        if (node.mesh >= 0 && node.mesh < (int)model.meshes.size())
            bindMesh(model.meshes[node.mesh]);
        for (int c : node.children) bindModelNodes(model.nodes[c]);
    }

    bool initialize(const char* filepath) {
        tinygltf::TinyGLTF loader;
        std::string err, warn;
        loaded = loader.LoadASCIIFromFile(&model, &err, &warn, filepath);
        if (!loaded) {
            std::cerr << "Failed to load bot glTF: " << filepath << " (" << err << ")" << std::endl;
            return false;
        }

        const auto& scene = model.scenes[model.defaultScene];
        for (int idx : scene.nodes) bindModelNodes(model.nodes[idx]);

        for (const auto& skin : model.skins) {
            SkinObject so;
            const auto& acc = model.accessors[skin.inverseBindMatrices];
            const auto& bv = model.bufferViews[acc.bufferView];
            const auto& buf = model.buffers[bv.buffer];
            const float* ptr = reinterpret_cast<const float*>(buf.data.data() + acc.byteOffset + bv.byteOffset);
            so.inverseBindMatrices.resize(acc.count);
            for (size_t j = 0; j < acc.count; ++j) {
                float m[16];
                std::memcpy(m, ptr + j * 16, 16 * sizeof(float));
                so.inverseBindMatrices[j] = glm::make_mat4(m);
            }
            so.globalJointTransforms.resize(skin.joints.size(), glm::mat4(1.0f));
            so.jointMatrices.resize(skin.joints.size(), glm::mat4(1.0f));
            skinObjects.push_back(so);
        }

        for (const auto& anim : model.animations) {
            AnimationObject ao;
            for (const auto& samp : anim.samplers) {
                SamplerObject s;
                const auto& inAcc = model.accessors[samp.input];
                const auto& inBv = model.bufferViews[inAcc.bufferView];
                const auto& inBuf = model.buffers[inBv.buffer];
                const unsigned char* inPtr = &inBuf.data[inBv.byteOffset + inAcc.byteOffset];
                int stride = inAcc.ByteStride(inBv);
                s.input.resize(inAcc.count);
                for (size_t i = 0; i < inAcc.count; ++i)
                    s.input[i] = *reinterpret_cast<const float*>(inPtr + i * stride);
                ao.samplers.push_back(s);
            }
            animationObjects.push_back(ao);
        }

        update(0.0f);
        return true;
    }

    void update(float time) {
        if (!loaded || model.animations.empty() || model.skins.empty()) return;

        const auto& anim = model.animations[0];
        const auto& ao = animationObjects[0];
        size_t numNodes = model.nodes.size();

        std::vector<glm::vec3> T(numNodes, glm::vec3(0.0f));
        std::vector<glm::quat> R(numNodes, glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
        std::vector<glm::vec3> S(numNodes, glm::vec3(1.0f));
        std::vector<bool> animated(numNodes, false);

        for (size_t i = 0; i < numNodes; ++i) {
            const auto& n = model.nodes[i];
            if (n.translation.size() == 3) T[i] = glm::vec3(n.translation[0], n.translation[1], n.translation[2]);
            if (n.rotation.size() == 4) R[i] = glm::quat(n.rotation[3], n.rotation[0], n.rotation[1], n.rotation[2]);
            if (n.scale.size() == 3) S[i] = glm::vec3(n.scale[0], n.scale[1], n.scale[2]);
        }

        for (const auto& ch : anim.channels) {
            int nodeIdx = ch.target_node;
            const auto& samp = anim.samplers[ch.sampler];
            const auto& outAcc = model.accessors[samp.output];
            const auto& outBv = model.bufferViews[outAcc.bufferView];
            const auto& outBuf = model.buffers[outBv.buffer];
            const auto& times = ao.samplers[ch.sampler].input;
            if (times.empty()) continue;

            int k0 = 0, k1 = 0;
            float factor = 0.0f;
            if (times.size() > 1 && times.back() > 0.0f) {
                float at = std::fmod(time, times.back());
                if (at >= times.front()) {
                    k0 = findKeyframeIndex(times, at);
                    k1 = k0 + 1;
                    float dt = times[k1] - times[k0];
                    factor = (dt > 0.0f) ? glm::clamp((at - times[k0]) / dt, 0.0f, 1.0f) : 0.0f;
                }
            }

            const unsigned char* outPtr = &outBuf.data[outBv.byteOffset + outAcc.byteOffset];
            animated[nodeIdx] = true;

            if (ch.target_path == "translation") {
                glm::vec3 v0, v1;
                std::memcpy(&v0, outPtr + k0 * 12, 12);
                std::memcpy(&v1, outPtr + k1 * 12, 12);
                T[nodeIdx] = glm::mix(v0, v1, factor);
            } else if (ch.target_path == "rotation") {
                float r0[4], r1[4];
                std::memcpy(r0, outPtr + k0 * 16, 16);
                std::memcpy(r1, outPtr + k1 * 16, 16);
                glm::quat q0(r0[3], r0[0], r0[1], r0[2]);
                glm::quat q1(r1[3], r1[0], r1[1], r1[2]);
                R[nodeIdx] = glm::normalize(glm::slerp(q0, q1, factor));
            } else if (ch.target_path == "scale") {
                glm::vec3 v0, v1;
                std::memcpy(&v0, outPtr + k0 * 12, 12);
                std::memcpy(&v1, outPtr + k1 * 12, 12);
                S[nodeIdx] = glm::mix(v0, v1, factor);
            }
        }

        std::vector<glm::mat4> localTransforms(numNodes, glm::mat4(1.0f));
        for (size_t i = 0; i < numNodes; ++i) {
            if (animated[i]) {
                localTransforms[i] = glm::translate(glm::mat4(1.0f), T[i]) *
                                     glm::mat4_cast(R[i]) *
                                     glm::scale(glm::mat4(1.0f), S[i]);
            } else {
                localTransforms[i] = getNodeTransform(model.nodes[i]);
            }
        }

        const auto& skin = model.skins[0];
        std::vector<glm::mat4> globalNodeTransforms(numNodes, glm::mat4(1.0f));
        computeGlobalNodeTransform(localTransforms, skin.joints[0], glm::mat4(1.0f), globalNodeTransforms);

        for (size_t j = 0; j < skin.joints.size(); ++j) {
            int nIdx = skin.joints[j];
            skinObjects[0].globalJointTransforms[j] = globalNodeTransforms[nIdx];
            skinObjects[0].jointMatrices[j] = globalNodeTransforms[nIdx] * skinObjects[0].inverseBindMatrices[j];
        }
    }

    void draw() const {
        if (!loaded) return;
        const auto& scene = model.scenes[model.defaultScene];
        for (int idx : scene.nodes) drawNode(model.nodes[idx]);
    }

    void drawNode(const tinygltf::Node& node) const {
        if (node.mesh >= 0 && node.mesh < (int)model.meshes.size()) {
            const auto& mesh = model.meshes[node.mesh];
            for (size_t i = 0; i < mesh.primitives.size(); ++i) {
                glBindVertexArray(primitiveObjects[i].vao);
                const auto& prim = mesh.primitives[i];
                const auto& idxAcc = model.accessors[prim.indices];
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, primitiveObjects[i].vbos.at(idxAcc.bufferView));
                glDrawElements(prim.mode, (GLsizei)idxAcc.count, idxAcc.componentType, BUFFER_OFFSET(idxAcc.byteOffset));
                glBindVertexArray(0);
            }
        }
        for (int c : node.children) drawNode(model.nodes[c]);
    }
};

struct WorldObject {
    enum Shape { BOX, SPHERE } shape;
    glm::vec3 center;
    glm::vec3 size;
    glm::vec3 color;
    float emissive = 0.0f;
    float reflective = 0.0f;
    int textureType = -1;
    glm::vec2 uvScale = glm::vec2(1.0f);
};

struct Chunk {
    int cx, cz;
    std::vector<WorldObject> objects;
    bool hasRunner = false;
    glm::vec3 runnerOrigin;
};

struct InfiniteWorld {
    static constexpr float CHUNK_SIZE = 24.0f;

    Chunk centralPlaza;
    std::vector<Chunk*> activeChunks;

    MeshBuffers cubeMesh;
    MeshBuffers sphereMesh;
    GLuint groundTex = 0;
    GLuint facadeTex = 0;
    SkinnedBot bot;

    void initialize() {
        cubeMesh.createCube();
        sphereMesh.createSphere();
        groundTex = createProceduralTexture(0);
        facadeTex = createProceduralTexture(1);
        bot.initialize("../project/model/bot/bot.gltf");

        // Day 1: Single static plaza chunk at (0, 0)
        centralPlaza.cx = 0;
        centralPlaza.cz = 0;

        WorldObject ground;
        ground.shape = WorldObject::BOX;
        ground.center = glm::vec3(0.0f, -0.5f, 0.0f);
        ground.size = glm::vec3(CHUNK_SIZE, 1.0f, CHUNK_SIZE);
        ground.color = glm::vec3(0.75f, 0.78f, 0.84f);
        ground.textureType = 0;
        ground.uvScale = glm::vec2(4.0f, 4.0f);
        centralPlaza.objects.push_back(ground);

        const glm::vec2 offsets[4] = {
            {-7.8f, -7.8f}, {7.8f, -7.8f}, {-7.8f, 7.8f}, {7.8f, 7.8f}
        };
        const glm::vec3 palette[4] = {
            glm::vec3(0.85f, 0.55f, 0.45f),
            glm::vec3(0.45f, 0.72f, 0.88f),
            glm::vec3(0.76f, 0.78f, 0.82f),
            glm::vec3(0.86f, 0.74f, 0.48f)
        };
        const float heights[4] = { 12.0f, 16.5f, 10.0f, 14.0f };

        for (int i = 0; i < 4; ++i) {
            WorldObject b;
            b.shape = WorldObject::BOX;
            b.center = glm::vec3(offsets[i].x, heights[i] * 0.5f, offsets[i].y);
            b.size = glm::vec3(5.2f, heights[i], 5.2f);
            b.color = palette[i];
            b.textureType = 1;
            b.uvScale = glm::vec2(1.0f, heights[i] / 6.0f);
            centralPlaza.objects.push_back(b);
        }

        WorldObject ped;
        ped.shape = WorldObject::BOX;
        ped.center = glm::vec3(0.0f, 0.6f, 0.0f);
        ped.size = glm::vec3(2.8f, 1.2f, 2.8f);
        ped.color = glm::vec3(0.28f, 0.31f, 0.38f);
        centralPlaza.objects.push_back(ped);

        WorldObject orb;
        orb.shape = WorldObject::SPHERE;
        orb.center = glm::vec3(0.0f, 2.55f, 0.0f);
        orb.size = glm::vec3(1.35f);
        orb.color = glm::vec3(0.95f, 0.97f, 1.0f);
        orb.reflective = 1.0f;
        centralPlaza.objects.push_back(orb);

        centralPlaza.hasRunner = true;
        centralPlaza.runnerOrigin = glm::vec3(0.0f, 0.0f, 4.8f);
        activeChunks.push_back(&centralPlaza);
    }

    void update(const glm::vec3& cameraPos, float animTime) {
        (void)cameraPos;
        bot.update(animTime);
    }
};
