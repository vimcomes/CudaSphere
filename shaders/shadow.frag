#version 330 core
in vec3 vWorldPos;
out vec4 FragColor;

uniform vec3 uLightPos;
uniform vec3 uSpherePos;
uniform float uSphereRadius;
uniform vec3 uShadowColor;
uniform float uShadowAlpha;
uniform float uSoftness;
uniform float uSphereOpacity;
uniform float uShadowIntensity;

void main() {
    vec3 L = uLightPos;
    vec3 P = vWorldPos;
    vec3 O = uSpherePos;
    float R = uSphereRadius;

    vec3 dir = P - L;
    float len = length(dir);
    dir /= len;

    vec3 oc = L - O;
    float b = 2.0 * dot(oc, dir);
    float c = dot(oc, oc) - R * R;
    float disc = b * b - 4.0 * c;

    float shadow = 0.0;
    if (disc > 0.0) {
        float t = (-b - sqrt(disc)) / (2.0 * 1.0);
        if (t > 0.0 && t < len) {
            float closestT = dot(-oc, dir);
            float distToCenter = length(L + clamp(closestT, 0.0, len) * dir - O);
            float penumbra = uSoftness * R / max(len, 0.01);
            shadow = 1.0 - smoothstep(R - penumbra, R, distToCenter);
        }
    }

    float alpha = shadow * uShadowAlpha * uShadowIntensity * (1.0 - uSphereOpacity * 0.7);
    FragColor = vec4(uShadowColor, alpha);
}
