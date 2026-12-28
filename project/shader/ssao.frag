#version 330 core

out float FragColor;
in vec2 vUV;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D texNoise;
uniform vec3 samples[32];
uniform mat4 projection;
uniform vec2 noiseScale;
uniform float radius;
uniform float bias;

void main() {
    vec4 normSample = texture(gNormal, vUV);
    if (normSample.a < 0.5) {
        FragColor = 1.0;
        return;
    }

    vec3 fragPos = texture(gPosition, vUV).xyz;
    vec3 normal = normalize(normSample.xyz);
    vec3 randomVec = normalize(texture(texNoise, vUV * noiseScale).xyz);

    // Build TBN basis oriented along the surface normal; fallback avoids degeneracy on axis-aligned walls
    vec3 rawTangent = randomVec - normal * dot(randomVec, normal);
    vec3 tangent = (length(rawTangent) > 0.0001)
        ? normalize(rawTangent)
        : normalize(abs(normal.y) < 0.99 ? cross(vec3(0.0, 1.0, 0.0), normal)
                                         : cross(vec3(1.0, 0.0, 0.0), normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < 32; ++i) {
        vec3 samplePos = fragPos + (TBN * samples[i]) * radius;

        vec4 offset = projection * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        offset.xyz = offset.xyz * 0.5 + 0.5;

        if (offset.x < 0.0 || offset.x > 1.0 || offset.y < 0.0 || offset.y > 1.0)
            continue;

        vec4 occluder = texture(gPosition, offset.xy);
        if (occluder.a < 0.5)
            continue;

        float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(fragPos.z - occluder.z), 0.001));
        occlusion += (occluder.z >= samplePos.z + bias ? 1.0 : 0.0) * rangeCheck;
    }

    occlusion = 1.0 - (occlusion / 32.0);
    FragColor = pow(clamp(occlusion, 0.0, 1.0), 1.8);
}
