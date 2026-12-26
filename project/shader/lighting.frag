#version 330 core

out vec4 FragColor;
in vec2 vUV;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedoEmissive;
uniform sampler2D gWorldPos;

uniform mat4 uInvView;
uniform mat4 uInvProj;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uCameraPos;

void main() {
    vec4 normSample = texture(gNormal, vUV);
    if (normSample.a < 0.5) {
        FragColor = vec4(0.14, 0.17, 0.24, 1.0);
        return;
    }

    vec3 worldNormal = normalize(mat3(uInvView) * normalize(normSample.xyz));
    vec4 albedoEmissive = texture(gAlbedoEmissive, vUV);
    vec3 albedo = albedoEmissive.rgb;
    float emissive = albedoEmissive.a;
    vec4 wpRefl = texture(gWorldPos, vUV);
    vec3 worldPos = wpRefl.xyz;
    float reflective = wpRefl.a;

    vec3 L = normalize(uLightDir);
    vec3 V = normalize(uCameraPos - worldPos);
    vec3 H = normalize(L + V);

    float diff = max(dot(worldNormal, L), 0.0);
    float specPow = mix(24.0, 128.0, reflective);
    float spec = pow(max(dot(worldNormal, H), 0.0), specPow) * mix(0.25, 1.2, reflective);

    vec3 ambient = vec3(0.22, 0.26, 0.34) * albedo;
    vec3 direct = (albedo * diff + vec3(spec)) * uLightColor;
    vec3 hdrColor = ambient + direct + albedo * emissive * 1.5;

    vec3 mapped = vec3(1.0) - exp(-hdrColor * 1.15);
    mapped = pow(clamp(mapped, 0.0, 1.0), vec3(1.0 / 2.2));
    FragColor = vec4(mapped, 1.0);
}
