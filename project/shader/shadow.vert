#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 3) in vec4 aJoints;
layout(location = 4) in vec4 aWeights;

uniform mat4 uLightSpaceMatrix;
uniform mat4 uModel;
uniform int uSkinned;
uniform mat4 uJointMatrices[50];

void main() {
    vec4 pos = vec4(aPos, 1.0);
    if (uSkinned == 1) {
        mat4 skinMat =
            aWeights.x * uJointMatrices[int(aJoints.x)] +
            aWeights.y * uJointMatrices[int(aJoints.y)] +
            aWeights.z * uJointMatrices[int(aJoints.z)] +
            aWeights.w * uJointMatrices[int(aJoints.w)];
        pos = skinMat * pos;
    }
    gl_Position = uLightSpaceMatrix * uModel * pos;
}
