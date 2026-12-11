#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform float u_time;
uniform float surfaceDetail;

out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;

void main()
{
    vec3 localPos = vertexPosition;
    vec4 worldPos = matModel * vec4(localPos, 1.0);

    // GPU Vertex Wind Sway for outdoor Mire Woods foliage & grass (surfaceDetail = 4.0)
    if (surfaceDetail > 3.5)
    {
        float heightWeight = clamp((worldPos.y - 0.5) * 0.14, 0.02, 0.35);
        float wx = sin(u_time * 1.85 + worldPos.x * 0.45 + worldPos.z * 0.55) * 0.18 * heightWeight;
        float wz = cos(u_time * 1.45 + worldPos.z * 0.42 - worldPos.x * 0.38) * 0.13 * heightWeight;
        localPos.x += wx;
        localPos.z += wz;
        worldPos = matModel * vec4(localPos, 1.0);
    }

    fragPosition = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;

    mat3 normalMat = transpose(inverse(mat3(matModel)));
    fragNormal = normalize(normalMat * vertexNormal);

    gl_Position = mvp * vec4(localPos, 1.0);
}
