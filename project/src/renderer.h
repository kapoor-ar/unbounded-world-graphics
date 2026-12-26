#pragma once

#include "world.h"
#include <render/shader.h>

struct Renderer {
    int width = 1024, height = 768;
    const int SHADOW_SIZE = 2048;

    GLuint shadowProg = 0, gbufferProg = 0, lightingProg = 0;
    GLuint shadowFBO = 0, shadowMap = 0;
    GLuint gBufferFBO = 0, gPosTex = 0, gNormTex = 0, gAlbedoTex = 0, gWorldTex = 0, gDepthRBO = 0;
    GLuint quadVAO = 0, quadVBO = 0;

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

    void initialize(int w, int h) {
        width = w;
        height = h;
        createQuad();

        shadowProg   = LoadShadersFromFile("../project/shader/shadow.vert",  "../project/shader/shadow.frag");
        gbufferProg  = LoadShadersFromFile("../project/shader/gbuffer.vert", "../project/shader/gbuffer.frag");
        lightingProg = LoadShadersFromFile("../project/shader/quad.vert",    "../project/shader/lighting.frag");

        // 1. Shadow Map FBO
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

        // 2. G-Buffer FBO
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

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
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
                int fbWidth, int fbHeight) {

        // Pass 1: Camera-Following Directional Shadow Map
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

        // Pass 2: G-Buffer
        glBindFramebuffer(GL_FRAMEBUFFER, gBufferFBO);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(gbufferProg);
        glUniformMatrix4fv(glGetUniformLocation(gbufferProg, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(gbufferProg, "uProjection"), 1, GL_FALSE, glm::value_ptr(proj));
        drawWorldGeometry(world, gbufferProg, false);

        // Pass 3: Deferred Lighting + Shadows
        glDisable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fbWidth, fbHeight);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(lightingProg);

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gPosTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, gAlbedoTex);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, gWorldTex);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, shadowMap);
        glUniform1i(glGetUniformLocation(lightingProg, "gPosition"), 0);
        glUniform1i(glGetUniformLocation(lightingProg, "gNormal"), 1);
        glUniform1i(glGetUniformLocation(lightingProg, "gAlbedoEmissive"), 2);
        glUniform1i(glGetUniformLocation(lightingProg, "gWorldPos"), 3);
        glUniform1i(glGetUniformLocation(lightingProg, "shadowMap"), 4);

        glm::mat4 invView = glm::inverse(view);
        glm::mat4 invProj = glm::inverse(proj);
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uLightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpace));
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uInvView"), 1, GL_FALSE, glm::value_ptr(invView));
        glUniformMatrix4fv(glGetUniformLocation(lightingProg, "uInvProj"), 1, GL_FALSE, glm::value_ptr(invProj));
        glUniform3fv(glGetUniformLocation(lightingProg, "uLightDir"), 1, glm::value_ptr(lightDir));
        glUniform3fv(glGetUniformLocation(lightingProg, "uLightColor"), 1, glm::value_ptr(lightColor));
        glUniform3fv(glGetUniformLocation(lightingProg, "uCameraPos"), 1, glm::value_ptr(camPos));
        drawQuad();
    }
};
