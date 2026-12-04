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

static void CollectMeshes(const aiNode* node, std::vector<unsigned>& out)
{
    for (unsigned i = 0; i < node->mNumMeshes; i++) out.push_back(node->mMeshes[i]);
    for (unsigned i = 0; i < node->mNumChildren; i++) CollectMeshes(node->mChildren[i], out);
}

static bool WriteGroup(const aiScene* scene, const std::vector<unsigned>& meshIds,
    const std::string& outPath, const std::filesystem::path& srcDir,
    glm::vec3& outPivot)
{

    glm::vec3 mn(FLT_MAX), mx(-FLT_MAX);
    for (unsigned id : meshIds) {
        const aiMesh* m = scene->mMeshes[id];
        for (unsigned v = 0; v < m->mNumVertices; v++) {
            glm::vec3 p(m->mVertices[v].x, m->mVertices[v].y, m->mVertices[v].z);
            mn = glm::min(mn, p);
            mx = glm::max(mx, p);
        }
    }
    outPivot = (mn + mx) * 0.5f;   // gizmo in the middle of the tree
    // base-of-trunk pivot instead:
    // outPivot = glm::vec3((mn.x + mx.x) * 0.5f, mn.y, (mn.z + mx.z) * 0.5f);

    std::ofstream out(outPath, std::ios::binary);
    if (!out) return false;

    uint32_t meshCount = static_cast<uint32_t>(meshIds.size());
    out.write(reinterpret_cast<const char*>(&meshCount), sizeof(uint32_t));

    for (unsigned id : meshIds) {
        const aiMesh* mesh = scene->mMeshes[id];

        std::vector<Vertex> vertices(mesh->mNumVertices);
        for (unsigned i = 0; i < mesh->mNumVertices; i++) {
            Vertex& v = vertices[i];
            v.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z) - outPivot;
            v.Normal = mesh->HasNormals() ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z) : glm::vec3(0.f);
            v.TexCoords = mesh->mTextureCoords[0] ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y) : glm::vec2(0.f);
            if (mesh->HasTangentsAndBitangents()) {
                v.Tangent = glm::vec3(mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z);
                v.Bitangent = glm::vec3(mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z);
            }
        }

        std::vector<unsigned> indices;
        indices.reserve(mesh->mNumFaces * 3);
        for (unsigned f = 0; f < mesh->mNumFaces; f++)
            for (unsigned j = 0; j < mesh->mFaces[f].mNumIndices; j++)
                indices.push_back(mesh->mFaces[f].mIndices[j]);

        std::string tex;
        if (mesh->mMaterialIndex < scene->mNumMaterials) {
            aiString p;
            if (scene->mMaterials[mesh->mMaterialIndex]->GetTexture(aiTextureType_DIFFUSE, 0, &p) == AI_SUCCESS) {
                std::string raw = p.C_Str();
                std::replace(raw.begin(), raw.end(), '\\', '/');   // MTL files often use backslashes

                namespace fs = std::filesystem;
                fs::path texAbs = fs::absolute(srcDir / raw).lexically_normal();
                fs::path outDir = fs::absolute(fs::path(outPath).parent_path()).lexically_normal();
                tex = texAbs.lexically_relative(outDir).generic_string();   // e.g. "../trees/leaf.png"
                if (tex.empty()) tex = texAbs.string();                      // different drive: store absolute
            }
        }

        uint32_t vc = static_cast<uint32_t>(vertices.size());
        uint32_t ic = static_cast<uint32_t>(indices.size());
        uint32_t tl = static_cast<uint32_t>(tex.size());
        out.write(reinterpret_cast<const char*>(&vc), sizeof(uint32_t));
        out.write(reinterpret_cast<const char*>(&ic), sizeof(uint32_t));
        out.write(reinterpret_cast<const char*>(&tl), sizeof(uint32_t));
        out.write(reinterpret_cast<const char*>(vertices.data()), vc * sizeof(Vertex));
        out.write(reinterpret_cast<const char*>(indices.data()), ic * sizeof(unsigned));
        if (tl) out.write(tex.data(), tl);
    }
    return static_cast<bool>(out);
}

std::vector<CookedPart> AssetCompiler::CookModelSplit(const std::string& inputPath,
    const std::string& outputDir)
{
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(inputPath,
        aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs |
        aiProcess_CalcTangentSpace | aiProcess_JoinIdenticalVertices);

    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        spdlog::error("AssetCompiler: Failed to parse '{}': {}", inputPath, importer.GetErrorString());
        return {};
    }

    std::filesystem::create_directories(outputDir);

    // One group per top-level node (OBJ 'o'/'g'); if there are none, the root is the group
    std::vector<std::pair<std::string, std::vector<unsigned>>> groups;
    if (scene->mRootNode->mNumChildren == 0) {
        std::vector<unsigned> ids;
        CollectMeshes(scene->mRootNode, ids);
        if (!ids.empty()) groups.push_back({ "part", std::move(ids) });
    }
    else {
        for (unsigned i = 0; i < scene->mRootNode->mNumChildren; i++) {
            const aiNode* node = scene->mRootNode->mChildren[i];
            std::vector<unsigned> ids;
            CollectMeshes(node, ids);
            if (ids.empty()) continue;
            groups.push_back({ node->mName.C_Str(), std::move(ids) });
        }
    }

    if (groups.size() == 1)
        spdlog::warn("AssetCompiler: '{}' has a single group, nothing to split.", inputPath);

    std::vector<CookedPart> parts;
    for (size_t i = 0; i < groups.size(); i++) {
        std::string name = groups[i].first;
        for (char& c : name)
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') c = '_';

        // Index prefix keeps names unique and the order stable
        auto outPath = (std::filesystem::path(outputDir) /
            ("part" + std::to_string(i) + "_" + name + ".WTHR")).string();
        const auto srcDir = std::filesystem::path(inputPath).parent_path();
        glm::vec3 pivot(0.f);
        if (WriteGroup(scene, groups[i].second, outPath,srcDir, pivot)) {
            spdlog::info("AssetCompiler: wrote '{}' ({} meshes)", outPath, groups[i].second.size());
            parts.push_back({ outPath, pivot });
        }
        else {
            spdlog::error("AssetCompiler: failed to write '{}'", outPath);
        }
    }
    return parts;
}