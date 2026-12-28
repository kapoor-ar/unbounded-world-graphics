#version 330 core

out vec4 FragColor;
in vec2 vUV;

uniform sampler2D sceneTex;
uniform sampler2D bloomTex;

uniform int uEnableBloom;
uniform float uBloomStrength;
uniform float uExposure;

void main() {
    vec3 hdrColor = texture(sceneTex, vUV).rgb;
    if (uEnableBloom == 1) {
        hdrColor += texture(bloomTex, vUV).rgb * uBloomStrength;
    }

    vec3 mapped = vec3(1.0) - exp(-hdrColor * uExposure);
    mapped = pow(clamp(mapped, 0.0, 1.0), vec3(1.0 / 2.2));
    FragColor = vec4(mapped, 1.0);
}
