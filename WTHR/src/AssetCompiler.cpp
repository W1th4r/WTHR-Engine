#include "AssetCompiler.hpp"
#include <fstream>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <Model.hpp>

bool AssetCompiler::CookModel(const std::string& inputPath, const std::string& outputPath) {
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(inputPath,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_FlipUVs |
        aiProcess_CalcTangentSpace |
        aiProcess_JoinIdenticalVertices);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) {
        spdlog::error("AssetCompiler: Failed to parse OBJ/MTL for '{}': {}", inputPath, importer.GetErrorString());
        return false;
    }

    std::ofstream outFile(outputPath, std::ios::binary);
    if (!outFile.is_open()) return false;

    uint32_t meshCount = scene->mNumMeshes;
    outFile.write(reinterpret_cast<const char*>(&meshCount), sizeof(uint32_t));

    for (unsigned int m = 0; m < meshCount; m++) {
        aiMesh* mesh = scene->mMeshes[m];

        // --- STEP A: Extract Vertices & Indices ---
        std::vector<Vertex> vertices(mesh->mNumVertices);
        for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
            vertices[i].Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
            vertices[i].Normal = mesh->HasNormals() ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z) : glm::vec3(0.0f);
            vertices[i].TexCoords = mesh->mTextureCoords[0] ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y) : glm::vec2(0.0f);
        }

        std::vector<unsigned int> indices;
        for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
            for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++) {
                indices.push_back(mesh->mFaces[i].mIndices[j]);
            }
        }

        // --- STEP B: Read Texture Path from .MTL via Assimp ---
        std::string textureFileName = "";
        if (mesh->mMaterialIndex < scene->mNumMaterials) {
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
            aiString texPath;

            // Query Diffuse map defined in the .mtl file
            if (material->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS) {
                // Extract filename only (e.g., "Oak_Leav.jpg")
                textureFileName = std::filesystem::path(texPath.C_Str()).filename().string();
                spdlog::info("Cooker: Sub-mesh {} bound to material texture '{}'", m, textureFileName);
            }
        }

        // --- STEP C: Write Mesh Data + Texture Path to .WTHR ---
        uint32_t vCount = static_cast<uint32_t>(vertices.size());
        uint32_t iCount = static_cast<uint32_t>(indices.size());
        uint32_t texStrLen = static_cast<uint32_t>(textureFileName.size());

        outFile.write(reinterpret_cast<const char*>(&vCount), sizeof(uint32_t));
        outFile.write(reinterpret_cast<const char*>(&iCount), sizeof(uint32_t));
        outFile.write(reinterpret_cast<const char*>(&texStrLen), sizeof(uint32_t));

        outFile.write(reinterpret_cast<const char*>(vertices.data()), vCount * sizeof(Vertex));
        outFile.write(reinterpret_cast<const char*>(indices.data()), iCount * sizeof(unsigned int));

        if (texStrLen > 0) {
            outFile.write(textureFileName.data(), texStrLen);
        }
    }

    outFile.close();
    spdlog::info("AssetCompiler: Successfully baked multi-material binary to '{}'", outputPath);
    return true;
}
bool AssetCompiler::ImportOBJ(const std::string& path)
{
    return false;
}
// Helper to scan the model's directory for diffuse & normal maps
std::vector<Texture> AssetCompiler::FindTexturesHeuristic(const std::string& modelFolderPath) {
    namespace fs = std::filesystem;
    std::vector<Texture> loadedTextures;

    if (!fs::exists(modelFolderPath) || !fs::is_directory(modelFolderPath)) {
        spdlog::warn("ModelLoader: Invalid directory for texture heuristic search: '{}'", modelFolderPath);
        return loadedTextures;
    }

    bool foundDiffuse = false;
    bool foundNormal = false;

    for (const auto& entry : fs::directory_iterator(modelFolderPath)) {
        if (!entry.is_regular_file()) continue;

        std::string filename = entry.path().filename().string();
        std::string lowerFilename = filename;
        for (char& c : lowerFilename) c = static_cast<char>(std::tolower(c));

        std::string ext = entry.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(c));

        // Supported texture formats
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp" || ext == ".dds") {

            // --- Diffuse / Albedo Map ---
            if (!foundDiffuse && (
                lowerFilename.find("diff") != std::string::npos ||
                lowerFilename.find("albedo") != std::string::npos ||
                lowerFilename.find("basecolor") != std::string::npos ||
                lowerFilename.find("_d.") != std::string::npos ||
                lowerFilename.find("_col.") != std::string::npos))
            {
                Texture tex;
                tex.type = "texture_diffuse1";
                tex.path = entry.path().string();

                if (tex.LoadFromFile(tex.path.c_str(), tex.type.c_str())) {
                    loadedTextures.push_back(tex);
                    foundDiffuse = true;
                    spdlog::info("ModelLoader: Successfully loaded diffuse map: '{}'", filename);
                }
            }
            // --- Normal Map ---
            else if (!foundNormal && (
                lowerFilename.find("norm") != std::string::npos ||
                lowerFilename.find("_n.") != std::string::npos ||
                lowerFilename.find("nrm") != std::string::npos))
            {
                Texture tex;
                tex.type = "texture_normal1";
                tex.path = entry.path().string();

                if (tex.LoadFromFile(tex.path.c_str(), tex.type.c_str())) {
                    loadedTextures.push_back(tex);
                    foundNormal = true;
                    spdlog::info("ModelLoader: Successfully loaded normal map: '{}'", filename);
                }
            }
        }
    }

    if (!foundDiffuse) {
        spdlog::warn("ModelLoader: No diffuse texture found in '{}'. Using fallback.", modelFolderPath);
    }
    if (!foundNormal) {
        spdlog::warn("ModelLoader: No normal map found in '{}'.", modelFolderPath);
    }

    return loadedTextures;
}
bool AssetCompiler::SaveWTHR(const std::string& path, const std::vector<Mesh>& meshes) {
    std::ofstream outFile(path, std::ios::binary);

    if (!outFile.is_open()) {
        spdlog::error("AssetCompiler: Failed to open path for SaveWTHR: '{}'", path);
        return false;
    }

    // 1. Write the TOTAL number of meshes
    uint32_t meshCount = static_cast<uint32_t>(meshes.size());
    outFile.write(reinterpret_cast<const char*>(&meshCount), sizeof(uint32_t));

    for (const Mesh& mesh : meshes) {
        // 2. Write the counts for THIS specific mesh
        uint32_t vCount = static_cast<uint32_t>(mesh.vertices.size());
        uint32_t iCount = static_cast<uint32_t>(mesh.indices.size());

        outFile.write(reinterpret_cast<const char*>(&vCount), sizeof(uint32_t));
        outFile.write(reinterpret_cast<const char*>(&iCount), sizeof(uint32_t));

        // 3. Write vertex & index binary blobs
        outFile.write(reinterpret_cast<const char*>(mesh.vertices.data()), vCount * sizeof(Vertex));
        outFile.write(reinterpret_cast<const char*>(mesh.indices.data()), iCount * sizeof(unsigned int));
    }

    outFile.close();
    spdlog::info("AssetCompiler: Saved WTHR file to '{}'", path);
    return true;
}
std::vector<std::shared_ptr<Model>> AssetCompiler::UnpackWTHRToModelPack(const std::string& wthrPath)
{
    std::ifstream inFile(wthrPath, std::ios::binary);
    if (!inFile.is_open()) {
        spdlog::error("AssetCompiler: Failed to open WTHR file: '{}'", wthrPath);
        return {};
    }

    std::filesystem::path modelFilePath(wthrPath);
    std::string modelFolder = modelFilePath.parent_path().string();

    uint32_t meshCount = 0;
    inFile.read(reinterpret_cast<char*>(&meshCount), sizeof(uint32_t));

    std::vector<std::shared_ptr<Model>> unpackedModels;
    unpackedModels.reserve(meshCount);

    for (uint32_t i = 0; i < meshCount; i++) {
        uint32_t vCount = 0, iCount = 0, texStrLen = 0;
        inFile.read(reinterpret_cast<char*>(&vCount), sizeof(uint32_t));
        inFile.read(reinterpret_cast<char*>(&iCount), sizeof(uint32_t));
        inFile.read(reinterpret_cast<char*>(&texStrLen), sizeof(uint32_t));

        std::vector<Vertex> vertices(vCount);
        std::vector<unsigned int> indices(iCount);

        inFile.read(reinterpret_cast<char*>(vertices.data()), vCount * sizeof(Vertex));
        inFile.read(reinterpret_cast<char*>(indices.data()), iCount * sizeof(unsigned int));

        std::string texFileName = "";
        if (texStrLen > 0) {
            texFileName.resize(texStrLen);
            inFile.read(&texFileName[0], texStrLen);
        }

        // Load texture for this specific mesh
        std::vector<Texture> meshTextures;
        if (!texFileName.empty()) {
            std::string fullTexPath = (std::filesystem::path(modelFolder) / texFileName).string();
            Texture tex;
            tex.type = "texture_diffuse1";
            tex.path = fullTexPath;
            if (tex.LoadFromFile(fullTexPath.c_str(), tex.type.c_str())) {
                meshTextures.push_back(tex);
            }
        }

        // Fallback texture check if no diffuse texture was loaded
        if (meshTextures.empty()) {
            Texture fallbackTex;
            fallbackTex.id = fallbackTex.LoadDefaultTexture();
            fallbackTex.type = "texture_diffuse1";
            fallbackTex.path = "internal_fallback_pink";
            meshTextures.push_back(fallbackTex);
        }

        // --- Create single-mesh Model ---
        auto standaloneModel = std::make_shared<Model>();

        // Option A: Direct vector access (if meshes is public)
        standaloneModel->meshes.emplace_back(std::move(vertices), std::move(indices), std::move(meshTextures));

        // Option B: Using AddMesh helper (if added to Model class)
        // standaloneModel->AddMesh(Mesh(std::move(vertices), std::move(indices), std::move(meshTextures)));

        unpackedModels.push_back(standaloneModel);
    }

    inFile.close();
    spdlog::info("AssetCompiler: Unpacked '{}' into {} separate standalone Model objects.", wthrPath, meshCount);
    return unpackedModels;
}