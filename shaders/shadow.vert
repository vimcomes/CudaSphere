#version 330 core
layout(location = 0) in vec3 aPos;

uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uLightPos;
uniform float uGroundY;

void main() {
    float t = (uGroundY - uLightPos.y) / (aPos.y - uLightPos.y);
    vec3 shadowPos = vec3(
        uLightPos.x + t * (aPos.x - uLightPos.x),
        uGroundY,
        uLightPos.z + t * (aPos.z - uLightPos.z)
    );
    gl_Position = uProj * uView * vec4(shadowPos, 1.0);
}
