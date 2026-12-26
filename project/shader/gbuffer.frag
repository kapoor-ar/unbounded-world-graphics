#version 330 core

layout(location = 0) out vec4 gPosition;
layout(location = 1) out vec4 gNormal;
layout(location = 2) out vec4 gAlbedoEmissive;
layout(location = 3) out vec4 gWorldPos;

in vec3 vViewPos;
in vec3 vViewNormal;
in vec3 vWorldPos;
in vec2 vUV;

uniform sampler2D uTexture;
uniform int uUseTexture;
uniform vec3 uBaseColor;
uniform float uEmissive;
uniform float uReflective;

void main() {
    vec3 color = uBaseColor;
    float emissiveOut = uEmissive;

    if (uUseTexture == 1) {
        vec4 texSample = texture(uTexture, vUV);
        color *= texSample.rgb;
        if (texSample.a > 0.5) {
            emissiveOut = max(emissiveOut, 1.8);
            color = mix(color, vec3(0.45, 0.85, 1.0), 0.7);
        }
    }

    gPosition = vec4(vViewPos, 1.0);
    gNormal = vec4(normalize(vViewNormal), 1.0);
    gAlbedoEmissive = vec4(color, emissiveOut);
    gWorldPos = vec4(vWorldPos, uReflective);
}
