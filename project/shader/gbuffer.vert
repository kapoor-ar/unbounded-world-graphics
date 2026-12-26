#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aJoints;
layout(location = 4) in vec4 aWeights;

out vec3 vViewPos;
out vec3 vViewNormal;
out vec3 vWorldPos;
out vec2 vUV;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform int uSkinned;
uniform mat4 uJointMatrices[50];
uniform vec2 uUVScale;

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    vec3 localNormal = aNormal;

    if (uSkinned == 1) {
        mat4 skinMat =
            aWeights.x * uJointMatrices[int(aJoints.x)] +
            aWeights.y * uJointMatrices[int(aJoints.y)] +
            aWeights.z * uJointMatrices[int(aJoints.z)] +
            aWeights.w * uJointMatrices[int(aJoints.w)];
        localPos = skinMat * localPos;
        localNormal = normalize(mat3(skinMat) * localNormal);
    }

    vec4 worldPos = uModel * localPos;
    vec4 viewPos = uView * worldPos;

    vWorldPos = worldPos.xyz;
    vViewPos = viewPos.xyz;
    vViewNormal = normalize(transpose(inverse(mat3(uView * uModel))) * localNormal);
    vUV = aUV * uUVScale;

    gl_Position = uProjection * viewPos;
}
