#pragma once

#include "world.h"
#include <render/shader.h>
#include <random>

struct Renderer {
    int width = 1024, height = 768;
    int rtWidth = 400, rtHeight = 300;
    const int SHADOW_SIZE = 2048;

    GLuint shadowProg = 0, gbufferProg = 0, ssaoProg = 0, ssaoBlurProg = 0;
    GLuint lightingProg = 0, blurProg = 0, compositeProg = 0;

    GLuint shadowFBO = 0, shadowMap = 0;
    GLuint gBufferFBO = 0, gPosTex = 0, gNormTex = 0, gAlbedoTex = 0, gWorldTex = 0, gDepthRBO = 0;
    GLuint ssaoFBO = 0, ssaoColorTex = 0, ssaoBlurFBO = 0, ssaoBlurTex = 0, noiseTex = 0;
    GLuint hdrFBO = 0, hdrColorTex = 0, hdrBrightTex = 0;
    GLuint pingpongFBO[2] = { 0, 0 }, pingpongTex[2] = { 0, 0 };
    GLuint rtTex = 0;

    GLuint quadVAO = 0, quadVBO = 0;
    std::vector<glm::vec3> ssaoKernel;

    void createQuad() {
        float q[] = {
            -1.0f,  1.0f, 0.0f, 1.0f,
            -1.0f, -1.0f, 0.0f, 0.0f,
             1.0f, -1.0f, 1.0f, 0.0f,
            -1.0f,  1.0f, 0.0f, 1.0f,
             1.0f, -1.0f, 1.0f, 0.0f,
             1.0f,  1.0f, 1.0f, 1.0f
        };
        glGenVertexArrays(1, &quadVAO);
        glGenBuffers(1, &quadVBO);
        glBindVertexArray(quadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
        glBindVertexArray(0);
    }

    void drawQuad() const {
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

    void setupSSAOKernel() {
        std::uniform_real_distribution<float> randF(0.0f, 1.0f);
        std::default_random_engine gen(42);

        ssaoKernel.clear();
        for (int i = 0; i < 32; ++i) {
            glm::vec3 s(randF(gen) * 2.0f - 1.0f, randF(gen) * 2.0f - 1.0f, randF(gen));
            s = glm::normalize(s) * randF(gen);
            float scale = float(i) / 32.0f;
            scale = glm::mix(0.1f, 1.0f, scale * scale);
            ssaoKernel.push_back(s * scale);
        }

        std::vector<glm::vec3> noise;
        noise.reserve(16);
        for (int i = 0; i < 16; ++i) {
            noise.emplace_back(randF(gen) * 2.0f - 1.0f, randF(gen) * 2.0f - 1.0f, 0.0f);
        }
        glGenTextures(1, &noiseTex);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 4, 4, 0, GL_RGB, GL_FLOAT, noise.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    static GLuint makeColorTex(int w, int h, GLint internalFmt, GLenum fmt, GLenum type, GLint filter = GL_NEAREST) {
        GLuint t;
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, w, h, 0, fmt, type, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return t;
    }

    void initialize(int w, int h, int rtW, int rtH) {
        width = w;
        height = h;
        rtWidth = rtW;
        rtHeight = rtH;
        createQuad();
        setupSSAOKernel();

        shadowProg    = LoadShadersFromFile("../project/shader/shadow.vert",  "../project/shader/shadow.frag");
        gbufferProg   = LoadShadersFromFile("../project/shader/gbuffer.vert", "../project/shader/gbuffer.frag");
        ssaoProg      = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/ssao.frag");
        ssaoBlurProg  = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/ssao_blur.frag");
        lightingProg  = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/lighting.frag");
        blurProg      = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/blur.frag");
        compositeProg = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/composite.frag");

        // Shadow map FBO
        glGenFramebuffers(1, &shadowFBO);
        glGenTextures(1, &shadowMap);
        glBindTexture(GL_TEXTURE_2D, shadowMap);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_SIZE, SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        float borderCol[] = { 1.0f, 1.0f, 1.0f, 1.0f };
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderCol);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        // G-Buffer FBO
        glGenFramebuffers(1, &gBufferFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, gBufferFBO);
        gPosTex    = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        gNormTex   = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        gAlbedoTex = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        gWorldTex  = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gPosTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, gNormTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, gAlbedoTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, gWorldTex, 0);
        GLuint gAtts[4] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3 };
        glDrawBuffers(4, gAtts);

        glGenRenderbuffers(1, &gDepthRBO);
        glBindRenderbuffer(GL_RENDERBUFFER, gDepthRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gDepthRBO);

        // SSAO and blur FBOs
        glGenFramebuffers(1, &ssaoFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
        ssaoColorTex = makeColorTex(width, height, GL_R16F, GL_RED, GL_FLOAT, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorTex, 0);

        glGenFramebuffers(1, &ssaoBlurFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
        ssaoBlurTex = makeColorTex(width, height, GL_R16F, GL_RED, GL_FLOAT, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoBlurTex, 0);

        // HDR lighting MRT FBO
        glGenFramebuffers(1, &hdrFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
        hdrColorTex  = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
        hdrBrightTex = makeColorTex(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrColorTex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, hdrBrightTex, 0);
        GLuint hdrAtts[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glDrawBuffers(2, hdrAtts);

        // Half-resolution ping-pong FBOs for bloom blur
        glGenFramebuffers(2, pingpongFBO);
        for (int i = 0; i < 2; ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[i]);
            pingpongTex[i] = makeColorTex(width / 2, height / 2, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongTex[i], 0);
        }

        // Texture receiving linear HDR output from the CPU ray tracer
        rtTex = makeColorTex(rtWidth, rtHeight, GL_RGB16F, GL_RGB, GL_FLOAT, GL_LINEAR);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void uploadRayTracedImage(const float* rgbData) const {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glBindTexture(GL_TEXTURE_2D, rtTex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, rtWidth, rtHeight, GL_RGB, GL_FLOAT, rgbData);
    }

    void drawWorldGeometry(const InfiniteWorld& world, GLuint prog, bool isShadowPass) const {
        GLint locModel   = glGetUniformLocation(prog, "uModel");
        GLint locSkinned = glGetUniformLocation(prog, "uSkinned");
        GLint locJoints  = glGetUniformLocation(prog, "uJointMatrices");

        glUniform1i(locSkinned, 0);
        for (const Chunk* ch : world.activeChunks) {
            for (const auto& obj : ch->objects) {
                glm::mat4 model = glm::translate(glm::mat4(1.0f), obj.center) * glm::scale(glm::mat4(1.0f), obj.size);
                glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(model));

                if (!isShadowPass) {
                    glUniform3fv(glGetUniformLocation(prog, "uBaseColor"), 1, glm::value_ptr(obj.color));
                    glUniform1f(glGetUniformLocation(prog, "uEmissive"), obj.emissive);
                    glUniform1f(glGetUniformLocation(prog, "uReflective"), obj.reflective);
                    glUniform2fv(glGetUniformLocation(prog, "uUVScale"), 1, glm::value_ptr(obj.uvScale));
                    if (obj.textureType >= 0) {
                        glUniform1i(glGetUniformLocation(prog, "uUseTexture"), 1);
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, obj.textureType == 0 ? world.groundTex : world.facadeTex);
                        glUniform1i(glGetUniformLocation(prog, "uTexture"), 0);
                    } else {
                        glUniform1i(glGetUniformLocation(prog, "uUseTexture"), 0);
                    }
                }

                if (obj.shape == WorldObject::BOX) world.cubeMesh.draw();
                else world.sphereMesh.draw();
            }
        }

        if (world.bot.loaded && !world.bot.skinObjects.empty()) {
            glUniform1i(locSkinned, 1);
            glUniformMatrix4fv(locJoints, (GLsizei)world.bot.skinObjects[0].jointMatrices.size(), GL_FALSE,
                               glm::value_ptr(world.bot.skinObjects[0].jointMatrices[0]));
            if (!isShadowPass) {
                glUniform1i(glGetUniformLocation(prog, "uUseTexture"), 0);
                glUniform3f(glGetUniformLocation(prog, "uBaseColor"), 0.88f, 0.90f, 0.94f);
                glUniform1f(glGetUniformLocation(prog, "uEmissive"), 0.0f);
                glUniform1f(glGetUniformLocation(prog, "uReflective"), 0.2f);
                glUniform2f(glGetUniformLocation(prog, "uUVScale"), 1.0f, 1.0f);
            }
            for (const Chunk* ch : world.activeChunks) {
                if (!ch->hasRunner) continue;
                glm::mat4 botModel = glm::translate(glm::mat4(1.0f), ch->runnerOrigin) *
                                     glm::scale(glm::mat4(1.0f), glm::vec3(0.012f));
                glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(botModel));
                world.bot.draw();
            }
        }
    }

    void render(const InfiniteWorld& world,
                const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                const glm::vec3& lightDir, const glm::vec3& lightColor,
                bool enableSSAO, bool enableBloom,
                int rtMode, float rtBlend, float splitPos,
                int fbWidth, int fbHeight) {

        // Camera-following directional shadow pass
        glm::vec3 snapCenter(std::floor(camPos.x), 0.0f, std::floor(camPos.z));
        glm::mat4 lightView = glm::lookAt(snapCenter + lightDir * 55.0f, snapCenter, glm::vec3(0, 1, 0));
        glm::mat4 lightProj = glm::ortho(-42.0f, 42.0f, -42.0f, 42.0f, 2.0f, 140.0f);
        glm::mat4 lightSpace = lightProj * lightView;

        glEnable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(shadowProg);
        glUniformMatrix4fv(glGetUniformLocation(shadowProg, "uLightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpace));
        drawWorldGeometry(world, shadowProg, true);

        // G-Buffer geometry pass
        glBindFramebuffer(GL_FRAMEBUFFER, gBufferFBO);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(gbufferProg);
        glUniformMatrix4fv(glGetUniformLocation(gbufferProg, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(gbufferProg, "uProjection"), 1, GL_FALSE, glm::value_ptr(proj));
        drawWorldGeometry(world, gbufferProg, false);

        glDisable(GL_DEPTH_TEST);

        // SSAO hemisphere sampling and blur passes
        if (enableSSAO) {
            glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
            glViewport(0, 0, width, height);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(ssaoProg);
            glUniform3fv(glGetUniformLocation(ssaoProg, "samples"), 32, glm::value_ptr(ssaoKernel[0]));
            glUniformMatrix4fv(glGetUniformLocation(ssaoProg, "projection"), 1, GL_FALSE, glm::value_ptr(proj));
            glUniform2f(glGetUniformLocation(ssaoProg, "noiseScale"), width / 4.0f, height / 4.0f);
            glUniform1f(glGetUniformLocation(ssaoProg, "radius"), 1.6f);
            glUniform1f(glGetUniformLocation(ssaoProg, "bias"), 0.04f);

            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gPosTex);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, noiseTex);
            glUniform1i(glGetUniformLocation(ssaoProg, "gPosition"), 0);
            glUniform1i(glGetUniformLocation(ssaoProg, "gNormal"), 1);
            glUniform1i(glGetUniformLocation(ssaoProg, "texNoise"), 2);
            drawQuad();

            glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
            glClear(GL_COLOR_BUFFER_BIT);
            glUseProgram(ssaoBlurProg);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, ssaoColorTex);
            glUniform1i(glGetUniformLocation(ssaoBlurProg, "ssaoInput"), 0);
            drawQuad();
        }

        // Deferred HDR lighting and bright-pass extraction
        glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(lightingProg);

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gPosTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, gAlbedoTex);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, gWorldTex);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, shadowMap);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, ssaoBlurTex);
        glUniform1i(glGetUniformLocation(lightingProg, "gPosition"), 0);
        glUniform1i(glGetUniformLocation(lightingProg, "gNormal"), 1);
        glUniform1i(glGetUniformLocation(lightingProg, "gAlbedoEmissive"), 2);
        glUniform1i(glGetUniformLocation(lightingProg, "gWorldPos"), 3);
        glUniform1i(glGetUniformLocation(lightingProg, "shadowMap"), 4);
        glUniform1i(glGetUniformLocation(lightingProg, "ssaoTex"), 5);

        glm::mat4 invView = glm::inverse(view);
        glm::mat4 invProj = glm::inverse(proj);
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uLightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpace));
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uInvView"), 1, GL_FALSE, glm::value_ptr(invView));
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uInvProj"), 1, GL_FALSE, glm::value_ptr(invProj));
        glUniform3fv(glGetUniformLocation(lightingProg, "uLightDir"), 1, glm::value_ptr(lightDir));
        glUniform3fv(glGetUniformLocation(lightingProg, "uLightColor"), 1, glm::value_ptr(lightColor));
        glUniform3fv(glGetUniformLocation(lightingProg, "uCameraPos"), 1, glm::value_ptr(camPos));
        glUniform1i(glGetUniformLocation(lightingProg, "uEnableSSAO"), enableSSAO ? 1 : 0);
        glUniform1f(glGetUniformLocation(lightingProg, "uBloomThreshold"), 1.05f);
        drawQuad();

        // Separable Gaussian blur across ping-pong targets
        int lastWritten = 0;
        if (enableBloom) {
            bool horizontal = true;
            glUseProgram(blurProg);
            glViewport(0, 0, width / 2, height / 2);
            for (int i = 0; i < 8; ++i) {
                int writeIdx = horizontal ? 1 : 0;
                glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[writeIdx]);
                glUniform1i(glGetUniformLocation(blurProg, "horizontal"), horizontal ? 1 : 0);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, i == 0 ? hdrBrightTex : pingpongTex[lastWritten]);
                glUniform1i(glGetUniformLocation(blurProg, "image"), 0);
                drawQuad();
                lastWritten = writeIdx;
                horizontal = !horizontal;
            }
        }

        // Composite OpenGL HDR, ray-traced HDR, and bloom with exposure tone mapping
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbWidth, fbHeight);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(compositeProg);

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, hdrColorTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, pingpongTex[lastWritten]);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, rtTex);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, gWorldTex);
        glUniform1i(glGetUniformLocation(compositeProg, "sceneTex"), 0);
        glUniform1i(glGetUniformLocation(compositeProg, "bloomTex"), 1);
        glUniform1i(glGetUniformLocation(compositeProg, "rtTex"), 2);
        glUniform1i(glGetUniformLocation(compositeProg, "gWorldPos"), 3);
        glUniform1i(glGetUniformLocation(compositeProg, "uEnableBloom"), enableBloom ? 1 : 0);
        glUniform1f(glGetUniformLocation(compositeProg, "uBloomStrength"), 0.55f);
        glUniform1f(glGetUniformLocation(compositeProg, "uExposure"), 1.15f);
        glUniform1i(glGetUniformLocation(compositeProg, "uRTMode"), rtMode);
        glUniform1f(glGetUniformLocation(compositeProg, "uRTBlend"), rtBlend);
        glUniform1f(glGetUniformLocation(compositeProg, "uSplitPos"), splitPos);
        drawQuad();
    }
};
