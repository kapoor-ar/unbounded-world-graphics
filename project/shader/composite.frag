#version 330 core

out vec4 FragColor;
in vec2 vUV;

uniform sampler2D sceneTex;
uniform sampler2D bloomTex;
uniform sampler2D rtTex;
uniform sampler2D gWorldPos;

uniform int uEnableBloom;
uniform float uBloomStrength;
uniform float uExposure;

// 0 = OpenGL only, 1 = Hybrid blend, 2 = Split-screen comparison, 3 = Full ray tracing
uniform int uRTMode;
uniform float uRTBlend;
uniform float uSplitPos;

void main() {
    vec3 oglHDR = texture(sceneTex, vUV).rgb;
    vec3 rtHDR = texture(rtTex, vUV).rgb;
    float reflective = texture(gWorldPos, vUV).a;

    vec3 hdrColor = oglHDR;
    bool drawDivider = false;

    if (uRTMode == 1) {
        float w = (reflective > 0.5) ? 1.0 : uRTBlend;
        hdrColor = mix(oglHDR, rtHDR, w);
    } else if (uRTMode == 2) {
        hdrColor = (vUV.x < uSplitPos) ? oglHDR : rtHDR;
        drawDivider = abs(vUV.x - uSplitPos) < 0.0022;
    } else if (uRTMode == 3) {
        hdrColor = rtHDR;
    }

    if (uEnableBloom == 1) {
        hdrColor += texture(bloomTex, vUV).rgb * uBloomStrength;
    }

    vec3 mapped = vec3(1.0) - exp(-hdrColor * uExposure);
    mapped = pow(clamp(mapped, 0.0, 1.0), vec3(1.0 / 2.2));

    if (drawDivider) {
        mapped = vec3(0.95, 0.97, 1.0);
    }

    FragColor = vec4(mapped, 1.0);
}
