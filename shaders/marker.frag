#version 330 core
out vec4 FragColor;

uniform vec3 uColor;

void main() {
    float d = length(gl_PointCoord - vec2(0.5));
    if (d > 0.5) discard;
    float alpha = smoothstep(0.5, 0.3, d);
    FragColor = vec4(uColor, alpha);
}
