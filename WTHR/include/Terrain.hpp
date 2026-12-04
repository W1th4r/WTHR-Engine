// Terrain.hpp
#pragma once
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/noise.hpp>

struct TerrainParams {
    int   resolution = 128;     // quads per side
    float size = 256.f;   // world units per side
    float heightScale = 30.f;
    float frequency = 0.01f;
    int   octaves = 5;
    float lacunarity = 2.f;
    float gain = 0.5f;
    float uvTiling = 32.f;    // texture repeats across the terrain
};

inline float SampleHeight(float x, float z, const TerrainParams& p)
{
    float amp = 1.f, freq = p.frequency, sum = 0.f, norm = 0.f;
    for (int i = 0; i < p.octaves; i++) {
        sum += glm::perlin(glm::vec2(x, z) * freq) * amp;
        norm += amp;
        amp *= p.gain;
        freq *= p.lacunarity;
    }
    return (sum / norm * 0.5f + 0.5f) * p.heightScale;   // 0..heightScale
}

inline void BuildTerrainMesh(const TerrainParams& p,
    std::vector<Vertex>& vertices,
    std::vector<unsigned>& indices)
{
    const int n = p.resolution + 1;
    const float step = p.size / p.resolution;
    const float e = step;                       // finite-difference offset for normals

    vertices.resize(size_t(n) * n);
    for (int j = 0; j < n; j++) {
        for (int i = 0; i < n; i++) {
            float x = (i * step) - p.size * 0.5f;   // centered on the origin
            float z = (j * step) - p.size * 0.5f;

            float h = SampleHeight(x, z, p);
            float dX = (SampleHeight(x + e, z, p) - SampleHeight(x - e, z, p)) / (2.f * e);
            float dZ = (SampleHeight(x, z + e, p) - SampleHeight(x, z - e, p)) / (2.f * e);

            Vertex& v = vertices[size_t(j) * n + i];
            v.Position = { x, h, z };
            v.Normal = glm::normalize(glm::vec3(-dX, 1.f, -dZ));
            v.Tangent = glm::normalize(glm::vec3(1.f, dX, 0.f));
            v.Bitangent = glm::normalize(glm::vec3(0.f, dZ, 1.f));
            v.TexCoords = { float(i) / p.resolution * p.uvTiling,
                            float(j) / p.resolution * p.uvTiling };
        }
    }

    indices.reserve(size_t(p.resolution) * p.resolution * 6);
    for (int j = 0; j < p.resolution; j++) {
        for (int i = 0; i < p.resolution; i++) {
            unsigned a = j * n + i, b = a + 1, c = a + n, d = c + 1;
            indices.insert(indices.end(), { a, c, b,  b, c, d });   // CCW seen from above
        }
    }
}