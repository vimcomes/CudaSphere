#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTex;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat4 uNormalMatrix;
uniform vec3 uCamPos;

out vec3 vNormal;
out vec2 vTex;
out vec3 vWorldPos;
out vec3 vCamPos;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vCamPos = uCamPos;
    vNormal = mat3(uNormalMatrix) * aNormal;
    vTex = aTex;
    gl_Position = uProj * uView * worldPos;
}
