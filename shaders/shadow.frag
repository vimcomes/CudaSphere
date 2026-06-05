#version 330 core
out vec4 FragColor;

uniform vec3 uShadowColor;
uniform float uShadowAlpha;

void main() {
    FragColor = vec4(uShadowColor, uShadowAlpha);
}
