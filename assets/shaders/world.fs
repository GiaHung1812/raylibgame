#version 330

#define MAX_LIGHTS 12

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 ambientColor;
uniform float ambientStrength;

uniform vec3 sunDir;
uniform vec3 sunColor;
uniform float sunIntensity;

uniform vec3 fogColor;
uniform float fogDensity;
uniform float surfaceDetail;

uniform int lightCount;
uniform vec3 lightPos[MAX_LIGHTS];
uniform vec3 lightColor[MAX_LIGHTS];
uniform float lightRadius[MAX_LIGHTS];

out vec4 finalColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main()
{
    vec4 texelColor = texture(texture0, fragTexCoord);
    vec4 baseAlbedo = texelColor * colDiffuse * fragColor;

    // Subtle procedural stone/ground variation on untextured world blocks
    if (surfaceDetail > 0.5)
    {
        vec2 uv = (abs(fragNormal.y) > 0.6) ? fragPosition.xz : vec2(fragPosition.x + fragPosition.z, fragPosition.y);
        float grain = valueNoise(uv * 2.4) * 0.65 + valueNoise(uv * 6.5) * 0.35;
        float shade = mix(0.88, 1.08, grain);

        // Faint stone course lines on walls and flagstone seams on floors
        vec2 tileUV = fract(uv * 0.5);
        float seamX = smoothstep(0.0, 0.03, tileUV.x) * smoothstep(0.0, 0.03, 1.0 - tileUV.x);
        float seamY = smoothstep(0.0, 0.03, tileUV.y) * smoothstep(0.0, 0.03, 1.0 - tileUV.y);
        float seam = mix(0.84, 1.0, seamX * seamY);

        baseAlbedo.rgb *= shade * seam;
    }

    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPosition);

    // Hemisphere ambient (ground slightly darker than sky-facing surfaces)
    float hemi = 0.72 + 0.28 * clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 lighting = ambientColor * ambientStrength * hemi;

    // Directional sun / moonlight
    vec3 Lsun = normalize(-sunDir);
    float ndlSun = max(dot(N, Lsun), 0.0);
    lighting += sunColor * (ndlSun * sunIntensity);

    // Subtle rim/specular highlight for 3D models (e.g., sword blade)
    if (surfaceDetail < 0.5)
    {
        vec3 Hsun = normalize(Lsun + V);
        float specSun = pow(max(dot(N, Hsun), 0.0), 28.0) * 0.35 * sunIntensity;
        lighting += sunColor * specSun;
    }

    // Dynamic point lights (Braziers & campfires)
    float totalFireGlow = 0.0;
    int count = clamp(lightCount, 0, MAX_LIGHTS);
    for (int i = 0; i < count; ++i)
    {
        vec3 toLight = lightPos[i] - fragPosition;
        float dist = length(toLight);
        float radius = lightRadius[i];
        if (dist >= radius || radius <= 0.001)
            continue;

        vec3 L = toLight / max(dist, 0.0001);
        float falloff = 1.0 - (dist / radius);
        float atten = falloff * falloff;

        // Soft wrap diffuse so floors and nearby walls catch rich warm firelight
        float wrapNdl = max(dot(N, L), 0.0) * 0.75 + 0.25;
        lighting += lightColor[i] * (wrapNdl * atten * 2.15);
        totalFireGlow += atten;

        if (surfaceDetail < 0.5)
        {
            vec3 H = normalize(L + V);
            float spec = pow(max(dot(N, H), 0.0), 24.0) * 0.55 * atten;
            lighting += lightColor[i] * spec;
        }
    }

    vec3 litColor = baseAlbedo.rgb * lighting;

    // Exponential squared distance fog (firelight pierces slightly through mist)
    float camDist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-pow(camDist * fogDensity, 2.0));
    fogFactor = clamp(fogFactor * (1.0 - clamp(totalFireGlow * 0.35, 0.0, 0.45)), 0.0, 1.0);

    vec3 result = mix(litColor, fogColor, fogFactor);
    finalColor = vec4(result, baseAlbedo.a);
}
