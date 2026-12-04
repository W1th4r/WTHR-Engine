#pragma once
#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>
#include <sol/forward.hpp>
#include <filesystem>
#include <string>
#include <unordered_map>

#include <Scripts.hpp>        // Script member (by value)
#include "Camera.hpp"         // Camera member (by value)
#include "Components.hpp"     // Texture, needed complete for the unordered_map member
#include "Terrain.hpp"
// Forward declarations
struct GLFWwindow;
class GLContextWorker;
struct Transform;   // match class/struct to your real definition

enum class CameraType { Player, Editor, FreeCam };
enum class State { Edit, Playing, Paused };

class Scene {
public:
	inline static State m_SceneState = State::Edit;

	Scene();
	~Scene();

	Scene(const Scene&) = delete;
	Scene& operator=(const Scene&) = delete;

	void SetWorker(GLFWwindow* window);
	void print_transform(const Transform& t);

	entt::registry& GetRegistry() { return m_Registry; }
	Camera& GetCamera();
	CameraType GetCameraType() { return m_CameraType; }
	void setCameraType(CameraType type) { m_CameraType = type; }
	std::unordered_map<std::string, Texture>& GetTextures() { return m_Textures; }

	void registerLua(sol::state& lua);
	entt::entity CreateTerrain(const TerrainParams& params, const glm::vec3& position);
	void CreateCubeGrid(int width, int length, int height, glm::vec3 pos = glm::vec3(0.f));
	entt::entity CreatePlayer(const glm::vec3& position = glm::vec3(0.f));
	entt::entity CreateCube(const glm::vec3& position = glm::vec3(0.f));
	entt::entity CreateSphere(const glm::vec3& position = glm::vec3(0.f));
	entt::entity CreateBullet(glm::vec3 position, glm::vec3 dir);
	std::vector<entt::entity> CreateModelsFromPack(const std::filesystem::path& source);
	entt::entity CreateModelFromPack(const std::filesystem::path& source, int index);
	entt::entity CreateModel(const std::string& path, const glm::vec3& position = glm::vec3(0.f));

	void Save(const std::filesystem::path&);
	void Load(const std::filesystem::path&);

	// Play/pause snapshot
	entt::registry GetRegistrySnapshot() const;
	void SetRegistry(const entt::registry& srcReg);

	template<typename T>
	bool HasComponent(entt::entity entity) { return m_Registry.any_of<T>(entity); }

	template<typename T>
	T& GetComponent(entt::entity entity) { return m_Registry.get<T>(entity); }

	template<typename T, typename... Args>
	T& AddComponent(entt::entity entity, Args&&... args) {
		return m_Registry.emplace<T>(entity, std::forward<Args>(args)...);
	}

	GLContextWorker* m_Worker = nullptr;
	Script m_Script;

private:
	std::unordered_map<std::string, Texture> m_Textures;
	entt::registry m_Registry;
	Camera m_Camera;
	CameraType m_CameraType = CameraType::Editor;
};