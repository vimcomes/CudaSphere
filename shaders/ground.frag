#version 330 core
in vec3 vWorldPos;
out vec4 FragColor;

uniform vec3 uColor1;
uniform vec3 uColor2;
uniform float uGridSize;

void main() {
    float cx = floor(vWorldPos.x / uGridSize);
    float cz = floor(vWorldPos.z / uGridSize);
    float checker = mod(cx + cz, 2.0);
    vec3 color = mix(uColor1, uColor2, checker);
    FragColor = vec4(color, 1.0);
}
