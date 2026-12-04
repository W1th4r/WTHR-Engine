#pragma once

#include <assimp/Importer.hpp>
#include <string>
#include <vector>
#include "Mesh.hpp" 
#include <memory>

class Model;
struct CookedPart {
    std::string path;   // the .WTHR written for this tree
    glm::vec3   pivot;  // original center in the source file (use as spawn position)
};

class AssetCompiler {
public:
    // Main entry point: Takes "tree.obj", produces "tree.wthr"
    bool CookModel(const std::string& inputPath, const std::string& outputPath);
    static std::vector<Texture> FindTexturesHeuristic(const std::string& modelFolder);
    static std::vector<CookedPart> CookModelSplit(const std::string& inputPath, const std::string& outputDir);

private:
    // Step 1: Wrap Assimp logic
    bool ImportOBJ(const std::string& path);

    // Step 2: The "Programmer Power" logic (Fixing the artist's mistakes)

    // Step 3: Write the WTHR binary file
    bool SaveWTHR(const std::string& path, const std::vector<Mesh>& meshes);


    // Data held during the cooking process
    std::vector<Vertex> m_Vertices;
    std::vector<unsigned int> m_Indices;
    std::vector<std::string> m_TexturePaths;
    std::string m_Directory;
};