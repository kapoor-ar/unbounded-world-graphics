#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "world.h"
#include "renderer.h"
#include "raytracer.h"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <algorithm>

static int windowWidth = 1024;
static int windowHeight = 768;
static int rtWidth = 400;
static int rtHeight = 300;

static glm::vec3 camPos(0.0f, 3.2f, 11.5f);
static float camYaw = -90.0f;
static float camPitch = -6.0f;
static float FoV = 50.0f;
static bool dragging = false;
static double lastMouseX = 0.0, lastMouseY = 0.0;

static bool playAnimation = true;
static float playbackSpeed = 1.5f;
static bool enableSSAO = true;
static bool enableBloom = true;
static int rtMode = 0; // 0: OFF, 1: HYBRID, 2: SPLIT, 3: FULL
static float rtBlend = 0.50f;
static float splitPos = 0.50f;

static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GL_TRUE);
    if (key == GLFW_KEY_SPACE)  playAnimation = !playAnimation;
    if (key == GLFW_KEY_O)      enableSSAO = !enableSSAO;
    if (key == GLFW_KEY_B)      enableBloom = !enableBloom;
    if (key == GLFW_KEY_R)      rtMode = (rtMode + 1) % 4;
    if (key == GLFW_KEY_1)      playbackSpeed = std::max(0.5f, playbackSpeed - 0.5f);
    if (key == GLFW_KEY_2)      playbackSpeed = std::min(5.0f, playbackSpeed + 0.5f);
}

static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        dragging = (action == GLFW_PRESS);
        glfwGetCursorPos(window, &lastMouseX, &lastMouseY);
    }
}

static void cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!dragging) return;
    float dx = float(xpos - lastMouseX) * 0.22f;
    float dy = float(lastMouseY - ypos) * 0.22f;
    lastMouseX = xpos;
    lastMouseY = ypos;
    camYaw += dx;
    camPitch = glm::clamp(camPitch + dy, -75.0f, 75.0f);
}

static const char* rtModeName(int mode) {
    switch (mode) {
        case 1: return "HYBRID";
        case 2: return "SPLIT";
        case 3: return "FULL";
        default: return "OFF";
    }
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, "Tracing the Unbounded World", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);

    if (gladLoadGL(glfwGetProcAddress) == 0) {
        std::cerr << "Failed to initialize GLAD." << std::endl;
        return -1;
    }

    glDisable(GL_CULL_FACE);

    InfiniteWorld world;
    world.initialize();

    Renderer renderer;
    renderer.initialize(windowWidth, windowHeight, rtWidth, rtHeight);

    RayTracer rayTracer;
    rayTracer.initialize(rtWidth, rtHeight);

    glm::vec3 lightDir = glm::normalize(glm::vec3(-0.45f, 0.72f, 0.52f));
    glm::vec3 lightColor(1.45f, 1.32f, 1.15f);

    double lastTime = glfwGetTime();
    float animTime = 0.0f;
    float fpsTimer = 0.0f;
    unsigned long frames = 0;

    std::cout << "\n=== Controls ===\n"
              << "W/S or UP/DOWN     : Move Forward / Backward\n"
              << "A/D                : Strafe Left / Right\n"
              << "LEFT/RIGHT Arrows  : Turn Left / Right\n"
              << "Q/E                : Move Down / Up\n"
              << "Left-Mouse Drag    : Free Look\n"
              << "O                  : Toggle SSAO\n"
              << "B                  : Toggle Bloom\n"
              << "R                  : Cycle Ray Tracing (OFF -> HYBRID -> SPLIT -> FULL)\n"
              << "[ / ]              : Adjust Split Curtain (SPLIT) or Blend Weight (HYBRID)\n"
              << "SPACE              : Pause / Resume Animation (Pausing enables progressive RT)\n"
              << "1 / 2              : Decrease / Increase Animation Speed\n";

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = float(now - lastTime);
        lastTime = now;

        float moveSpeed = 10.5f * dt;
        float turnSpeed = 75.0f * dt;

        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)  camYaw -= turnSpeed;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camYaw += turnSpeed;

        glm::vec3 front(
            std::cos(glm::radians(camYaw)) * std::cos(glm::radians(camPitch)),
            std::sin(glm::radians(camPitch)),
            std::sin(glm::radians(camYaw)) * std::cos(glm::radians(camPitch))
        );
        front = glm::normalize(front);
        glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0, 1, 0)));
        glm::vec3 up    = glm::normalize(glm::cross(right, front));

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            camPos += front * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            camPos -= front * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camPos -= right * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camPos += right * moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) camPos.y += moveSpeed;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) camPos.y = std::max(1.2f, camPos.y - moveSpeed);

        if (glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS) {
            if (rtMode == 2) splitPos = std::max(0.05f, splitPos - 0.6f * dt);
            else if (rtMode == 1) rtBlend = std::max(0.0f, rtBlend - 0.6f * dt);
        }
        if (glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS) {
            if (rtMode == 2) splitPos = std::min(0.95f, splitPos + 0.6f * dt);
            else if (rtMode == 1) rtBlend = std::min(1.0f, rtBlend + 0.6f * dt);
        }

        if (playAnimation) animTime += dt * playbackSpeed;
        world.update(camPos, animTime);

        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        float aspect = float(windowWidth) / float(windowHeight);
        glm::mat4 view = glm::lookAt(camPos, camPos + front, up);
        glm::mat4 proj = glm::perspective(glm::radians(FoV), aspect, 0.2f, 180.0f);

        if (rtMode != 0) {
            bool allowAccum = !playAnimation;
            rayTracer.render(world, view, proj, camPos, lightDir, lightColor, allowAccum);
            renderer.uploadRayTracedImage(rayTracer.getBuffer());
        } else {
            rayTracer.resetAccumulation();
        }

        renderer.render(world, view, proj, camPos, lightDir, lightColor,
                        enableSSAO, enableBloom, rtMode, rtBlend, splitPos, fbW, fbH);

        frames++;
        fpsTimer += dt;
        if (fpsTimer > 0.5f) {
            float fps = frames / fpsTimer;
            frames = 0;
            fpsTimer = 0.0f;
            std::stringstream ss;
            ss << std::fixed << std::setprecision(1)
               << "Tracing the Unbounded World | FPS: " << fps
               << " | SSAO:" << (enableSSAO ? "ON" : "OFF")
               << " | Bloom:" << (enableBloom ? "ON" : "OFF")
               << " | RT:" << rtModeName(rtMode);
            if (rtMode != 0) {
                ss << " (" << rayTracer.sampleCount << " spp)";
            }
            glfwSetWindowTitle(window, ss.str().c_str());
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
