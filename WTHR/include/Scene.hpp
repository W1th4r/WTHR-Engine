#pragma once
#include <entt/entt.hpp>
#include <memory>
#include <filesystem>

#include <Scripts.hpp>
#include "Components.hpp"
#include "PrimitiveShape.hpp"
#include "Model.hpp"
#include <GLContextWorker.hpp>
#include "Camera.hpp"
#include <entt/entity/storage.hpp>
#include <entt/entity/registry.hpp>
#include <asio.hpp>
#include <AssetCompiler.hpp>

enum class CameraType {
	Player,
	Editor,
	FreeCam
};
enum class State { Edit, Playing, Paused };

class Scene {
public:
	inline static State m_SceneState = State::Edit;
	Scene()
	{
		spdlog::set_level(spdlog::level::debug);
		spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");
	}
	//Scene(GLFWwindow* window) : worker(window)
	//{
	//	spdlog::set_level(spdlog::level::debug);
	//	spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");
	//}
	~Scene()
	{
		delete m_Worker;
		m_Worker = nullptr;
	}
	void SetWorker(GLFWwindow* window)
	{
		// Use 'new' because it's a pointer. 
		// This calls the explicit constructor.
		m_Worker = new GLContextWorker(window);
	}
	void print_transform(const Transform& t) {
		std::cout << "Position: (" << t.position.x << ", " << t.position.y << ", " << t.position.z << ")\n";
		std::cout << "Rotation: (" << t.rotation.x << ", " << t.rotation.y << ", " << t.rotation.z << ")\n";
		std::cout << "Scale:    (" << t.scale.x << ", " << t.scale.y << ", " << t.scale.z << ")\n";
	}
	entt::registry& GetRegistry() { return m_Registry; }
	Camera& GetCamera()
	{
		Camera* foundCamera = nullptr;

		switch (m_CameraType)
		{
		case CameraType::Player:
			m_Registry.view<Camera>().each([&](auto entity, Camera& camera) {
				// Here, decide which camera is the player camera
				// For example, check if this entity has PlayerController
				if (m_Registry.any_of<Camera>(entity)) {
					foundCamera = &camera;
				}
				});
			if (foundCamera) return *foundCamera;
			//throw std::runtime_error("No camera found for the selected type");
			return m_Camera;
			break;
		case CameraType::Editor:
			return m_Camera;
			break;
		case CameraType::FreeCam:
			break;
		}

	}
	CameraType GetCameraType() { return m_CameraType; }
	void setCameraType(CameraType type) { m_CameraType = type; }
	std::unordered_map<std::string, Texture>& GetTextures() { return m_Textures; }; // path or name → texture data


	void registerLua(sol::state& lua) {
		lua.set_function("CreateBullet", [this](glm::vec3 pos, glm::vec3 dir) {
			CreateBullet(pos, dir);
			});

		lua.set_function("getPlayerFacing", [this](entt::entity entity) -> glm::vec3 {
			if (this->GetRegistry().any_of<Camera>(entity)) {
				auto& transform = GetRegistry().get<Camera>(entity);
				return transform.Front;
			}
			return glm::vec3(0.0f, 0.0f, 1.0f);
			});
	}

	void CreateCubeGrid(int width, int length, int height, glm::vec3 pos = glm::vec3(0.f))
	{

		for (int i = 0; i < width; i++)
		{
			for (int j = 0; j < length; j++)
			{
				for (int k = 0; k < height; k++)
				{
					CreateCube(glm::vec3(i * 1.1, j * 1.1, k * 1.1));
				}
			}
		}

	}

	entt::entity CreatePlayer(const glm::vec3& position = glm::vec3(0.f)) {
		auto entity = m_Registry.create();
		Transform& trans = m_Registry.emplace<Transform>(entity, position);
		m_Registry.emplace<PlayerController>(entity, PlayerController());
		m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Cube>());
		Camera& camera = m_Registry.emplace<Camera>(entity, Camera());
		trans.scale.y *= 2;
		camera.GetViewMatrix();
		camera.Front = glm::vec3(0.f);
		camera.Position = glm::vec3(0.f);

		return entity;
	}



	// -------------------------
	// Helper to create a cube
	// -------------------------
	entt::entity CreateCube(const glm::vec3& position = glm::vec3(0.f)) {
		auto entity = m_Registry.create();
		m_Registry.emplace<Transform>(entity, position);
		auto& mesh = m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Cube>());
		auto it = m_Textures.find("stone.png");
		if (it != m_Textures.end())
		{
			mesh.mesh->mesh.textures.push_back(it->second);
			m_Registry.emplace<Texture>(entity);
		}
		return entity;
	}
	entt::entity CreateSphere(const glm::vec3& position = glm::vec3(0.f)) {
		auto entity = m_Registry.create();
		m_Registry.emplace<Transform>(entity, position);
		auto& mesh = m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Sphere>(0.5f, 36, 18));
		return entity;
	}
	entt::entity CreateBullet(glm::vec3 positon, glm::vec3 dir) {
		auto entity = m_Registry.create();
		m_Registry.emplace<Transform>(entity, GetCamera().Position);
		m_Registry.emplace<Color>(entity, glm::vec4(1.f));
		m_Registry.emplace<Bullet>(entity, positon, dir, 0.1f, true);
		m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Sphere>(0.1f, 36, 18));
		return entity;
	}

	// -------------------------
	// Helper to create a model (async)
	// -------------------------
	void CreateModelsFromPack(std::filesystem::path& filePath, int index)
	{
		std::vector<std::shared_ptr<Model>> sharedModels = m_Compiler.UnpackWTHRToModelPack(filePath.string());

		if (index >= sharedModels.size())
		{
			spdlog::warn("Index out of bounds");
			return;
		};
		if (sharedModels.size() <= 2) return; // Guard clause

		auto entity = m_Registry.create();

		// Add Transform component
		m_Registry.emplace<Transform>(entity, glm::vec3(0.f));

		// Create ThreadSafeModel wrapper
		auto modelWrapper = std::make_shared<ThreadSafeModel>();

		// Pass the unpacked model (shared_ptr) directly into the wrapper
		modelWrapper->SetModel(sharedModels[index]);

		// Attach to ECS registry
		m_Registry.emplace<ModelComponent>(entity, modelWrapper);
	}


	entt::entity CreateModel(const std::string& path, const glm::vec3& position = glm::vec3(0.f))
	{
		auto entity = m_Registry.create();

		// Add a Transform component
		m_Registry.emplace<Transform>(entity, position);

		// Create a ThreadSafeModel wrapper
		auto modelWrapper = std::make_shared<ThreadSafeModel>();

		// Add the ModelComponent to the registry
		m_Registry.emplace<ModelComponent>(entity, modelWrapper);

		// Reset wrapper just in case
		modelWrapper->Reset();

		// Queue asynchronous GPU load
		{
			std::filesystem::path fpath(path);
			std::filesystem::path cookedPath = fpath;
			cookedPath.replace_extension(".WTHR");

			if (!std::filesystem::exists(cookedPath))
			{
				m_Compiler.CookModel(path, cookedPath.string());
			}
		}
		m_Worker->AsyncLoadModel(modelWrapper, path);
		/*// 1. Surface-level check/compile (Fast path if already cooked)
	std::filesystem::path compiledPath = AssetCompiler::EnsureCompiled(path);

	// 2. Create the lightweight model handle/component
	ModelHandle handle = m_ModelRegistry.CreateEmpty();

	// 3. Send job off to worker to read binary .WTHR into GPU memory
	m_GLContextWorker->EnqueueJob([handle, compiledPath]() {
		// Load .WTHR binary directly into VBO/VAO
		GpuMeshData data = LoadWTHRBinary(compiledPath);

		// Atomically assign loaded mesh data to the model component
		handle->SetGpuData(data);
	});

	return handle;
	*/
		return entity;
	}

	void Save(const std::filesystem::path&);
	void Load(const std::filesystem::path&);


	template<typename T>
	bool HasComponent(entt::entity entity) {
		return m_Registry.any_of<T>(entity);
	}

	template<typename T>
	T& GetComponent(entt::entity entity) {
		return m_Registry.get<T>(entity);
	}

	template<typename T, typename... Args>
	T& AddComponent(entt::entity entity, Args&&... args) {
		return m_Registry.emplace<T>(entity, std::forward<Args>(args)...);
	}

	entt::registry GetRegistrySnapshot() {
		entt::registry snapshot; // This is the local "bucket" for your data

		// Use YOUR registry to find the components
		this->GetRegistry().view<MeshComponent, Transform>().each([&](auto entity, auto& mesh, auto& trans) {
			// Create the entity in the SNAPSHOT, not a buffer
			auto e = snapshot.create(entity);

			// Copy the data into the SNAPSHOT
			snapshot.emplace<MeshComponent>(e, mesh);
			snapshot.emplace<Transform>(e, trans);
			});

		return snapshot; // Return the filled bucket
	}
	void SetRegistry(entt::registry& srcReg) // Pass by reference to avoid the 'deleted function' error
	{
		// 1. Wipe the current data to start fresh
		this->m_Registry.clear();

		// 2. We must recreate the entities first. 
		// This ensures that when we call .each() later, the destination 
		// registry actually has an entity to attach the components to.
		for (auto entity : srcReg.storage<entt::entity>()) {
			this->m_Registry.create(entity);
		}

		// 3. Your specific structure: View Mesh and Transform and copy them
		srcReg.view<MeshComponent, Transform>().each([&](auto entity, auto& meshComp, auto& transform) {
			// Skip if mesh is null (per your previous requirement)
			if (!meshComp.mesh) return;

			// Copy the data into this->m_Registry
			// We use the same 'entity' ID because we mirrored them in step 2
			this->m_Registry.emplace<MeshComponent>(entity, meshComp);
			this->m_Registry.emplace<Transform>(entity, transform);
			});
	}


	GLContextWorker* m_Worker;
	Script m_Script;
private:
	std::unordered_map<std::string, Texture> m_Textures; // path or name → texture data
	entt::registry m_Registry;
	Camera m_Camera;
	AssetCompiler m_Compiler;
	CameraType m_CameraType = CameraType::Editor;
};
