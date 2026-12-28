#version 330 core

layout(location = 0) out vec4 FragColor;
layout(location = 1) out vec4 BrightColor;

in vec2 vUV;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedoEmissive;
uniform sampler2D gWorldPos;
uniform sampler2D shadowMap;
uniform sampler2D ssaoTex;

uniform mat4 uLightSpaceMatrix;
uniform mat4 uInvView;
uniform mat4 uInvProj;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uCameraPos;
uniform int uEnableSSAO;
uniform float uBloomThreshold;

vec3 evalSky(vec3 dir) {
    float t = clamp(dir.y, 0.0, 1.0);
    vec3 horizon = vec3(0.18, 0.24, 0.34);
    vec3 zenith  = vec3(0.03, 0.06, 0.14);
    vec3 sky = mix(horizon, zenith, pow(t, 0.55));

    float sunAmt = max(dot(normalize(dir), normalize(uLightDir)), 0.0);
    sky += vec3(1.0, 0.78, 0.52) * pow(sunAmt, 96.0) * 2.4;
    sky += vec3(0.95, 0.60, 0.35) * pow(sunAmt, 12.0) * 0.25;
    return sky;
}

float calcShadow(vec3 worldPos, vec3 worldNormal) {
    vec4 fragPosLightSpace = uLightSpaceMatrix * vec4(worldPos, 1.0);
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float bias = max(0.004 * (1.0 - dot(worldNormal, normalize(uLightDir))), 0.0008);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main() {
    vec4 normSample = texture(gNormal, vUV);

    vec4 clipPos = vec4(vUV * 2.0 - 1.0, 1.0, 1.0);
    vec4 viewRay = uInvProj * clipPos;
    viewRay /= viewRay.w;
    vec3 worldRayDir = normalize(mat3(uInvView) * viewRay.xyz);

    vec3 hdrColor;
    if (normSample.a < 0.5) {
        hdrColor = evalSky(worldRayDir);
    } else {
        vec3 worldNormal = normalize(mat3(uInvView) * normalize(normSample.xyz));
        vec4 albedoEmissive = texture(gAlbedoEmissive, vUV);
        vec3 albedo = albedoEmissive.rgb;
        float emissive = albedoEmissive.a;
        vec4 wpRefl = texture(gWorldPos, vUV);
        vec3 worldPos = wpRefl.xyz;
        float reflective = wpRefl.a;

        float ao = (uEnableSSAO == 1) ? texture(ssaoTex, vUV).r : 1.0;

        vec3 L = normalize(uLightDir);
        vec3 V = normalize(uCameraPos - worldPos);
        vec3 H = normalize(L + V);

        float diff = max(dot(worldNormal, L), 0.0);
        float specPow = mix(24.0, 128.0, reflective);
        float spec = pow(max(dot(worldNormal, H), 0.0), specPow) * mix(0.25, 1.2, reflective);
        float shadow = calcShadow(worldPos, worldNormal);

        vec3 ambient = vec3(0.22, 0.26, 0.34) * albedo * ao;
        vec3 direct = (albedo * diff + vec3(spec)) * uLightColor * (1.0 - shadow);

        if (reflective > 0.5) {
            vec3 reflDir = reflect(-V, worldNormal);
            direct += evalSky(reflDir) * 0.65;
        }

        hdrColor = ambient + direct + albedo * emissive * 1.8;

        float dist = length(uCameraPos - worldPos);
        float fogFactor = 1.0 - exp(-pow(dist * 0.0195, 2.0));
        vec3 horizDir = (length(worldRayDir.xz) > 0.001)
            ? normalize(vec3(worldRayDir.x, 0.0, worldRayDir.z))
            : vec3(0.0, 0.0, -1.0);
        vec3 fogColor = evalSky(horizDir);
        hdrColor = mix(hdrColor, fogColor, clamp(fogFactor, 0.0, 1.0));
    }

    FragColor = vec4(hdrColor, 1.0);
    float brightness = dot(hdrColor, vec3(0.2126, 0.7152, 0.0722));
    BrightColor = (brightness > uBloomThreshold) ? vec4(hdrColor, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
}
