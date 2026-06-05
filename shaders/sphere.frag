#version 330 core
in vec3 vNormal;
in vec2 vTex;
in vec3 vWorldPos;
out vec4 FragColor;

uniform sampler2D uTex;
uniform vec3 uLightPos;
uniform vec3 uAmbientColor;
uniform vec3 uDiffuseColor;
uniform vec3 uSpecularColor;
uniform float uShininess;
uniform float uAmbientStrength;
uniform float uLightIntensity;
uniform float uAlpha;

void main() {
    vec3 n = normalize(vNormal);
    vec3 L = normalize(uLightPos - vWorldPos);
    vec3 V = normalize(-vWorldPos);

    float diff = max(dot(n, L), 0.0);

    vec3 H = normalize(L + V);
    float spec = pow(max(dot(n, H), 0.0), uShininess);

    vec3 texColor = texture(uTex, vTex).rgb;
    vec3 ambient = uAmbientStrength * uAmbientColor * texColor;
    vec3 diffuse = diff * uDiffuseColor * texColor * uLightIntensity;
    vec3 specular = spec * uSpecularColor * uLightIntensity;

    vec3 color = ambient + diffuse + specular;
    color = color / (color + vec3(1.0));
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, uAlpha);
}
