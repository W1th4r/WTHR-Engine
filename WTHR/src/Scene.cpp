#include "Scene.hpp"
#include <spdlog/spdlog.h> // optional for logging
#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <entt/entt.hpp>
#include "Components.hpp" // Transform, MeshComponent, etc.
#include <iostream>
#include <spdlog/spdlog.h>
#include <PhysicsWorld.hpp>
#include "PrimitiveShape.hpp"
#include "Model.hpp"
#include <GLContextWorker.hpp>
#include <memory>
#include <sol/sol.hpp>
#include <AssetCompiler.hpp>


// Add new snapshot-able component types HERE only


// ---- Snapshot helpers (file-local) ----
namespace {
	using SnapshotComponents = entt::type_list<
		Transform, MeshComponent, ModelComponent,
		Color, Bullet, PlayerController, Camera, RigidBody, Collider
	>;

	template<typename T>
	void CopyPool(const entt::registry& src, entt::registry& dst)
	{
		const auto* pool = src.storage<T>();
		if (!pool) return;

		if constexpr (std::is_empty_v<T>) {
			for (auto entity : *pool)
				dst.emplace_or_replace<T>(entity);
		}
		else {
			for (auto [entity, component] : pool->each()) {
				if constexpr (std::is_same_v<T, MeshComponent>) {
					if (!component.mesh) continue;
				}
				dst.emplace_or_replace<T>(entity, component);
			}
		}
	}

	template<typename... T>
	void CopyAll(entt::type_list<T...>, const entt::registry& src, entt::registry& dst)
	{
		(CopyPool<T>(src, dst), ...);
	}

	void CopyEntities(const entt::registry& src, entt::registry& dst)
	{
		if (const auto* entities = src.storage<entt::entity>()) {
			for (auto entity : *entities)
				if (src.valid(entity)) dst.create(entity);
		}
	}

} // namespace


Scene::Scene()
{
	spdlog::set_level(spdlog::level::debug);
	spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");
}

Scene::~Scene()
{
	delete m_Worker;
	m_Worker = nullptr;
}

void Scene::SetWorker(GLFWwindow* window)
{
	delete m_Worker; // safe if already set or null
	m_Worker = new GLContextWorker(window);
}

void Scene::print_transform(const Transform& t)
{
	std::cout << "Position: (" << t.position.x << ", " << t.position.y << ", " << t.position.z << ")\n";
	std::cout << "Rotation: (" << t.rotation.x << ", " << t.rotation.y << ", " << t.rotation.z << ")\n";
	std::cout << "Scale:    (" << t.scale.x << ", " << t.scale.y << ", " << t.scale.z << ")\n";
}

Camera& Scene::GetCamera()
{
	switch (m_CameraType)
	{
	case CameraType::Player: {
		Camera* foundCamera = nullptr;
		m_Registry.view<Camera>().each([&](auto, Camera& camera) {
			foundCamera = &camera;
			});
		if (foundCamera) return *foundCamera;
		return m_Camera;
	}
	case CameraType::Editor:
	case CameraType::FreeCam:
	default:
		return m_Camera; // fixes the missing return on FreeCam
	}
}

void Scene::registerLua(sol::state& lua)
{
	lua.set_function("CreateBullet", [this](glm::vec3 pos, glm::vec3 dir) {
		CreateBullet(pos, dir);
		});

	lua.set_function("getPlayerFacing", [this](entt::entity entity) -> glm::vec3 {
		if (m_Registry.any_of<Camera>(entity))
			return m_Registry.get<Camera>(entity).Front;
		return glm::vec3(0.0f, 0.0f, 1.0f);
		});
}

void Scene::CreateCubeGrid(int width, int length, int height, glm::vec3 pos)
{
	for (int i = 0; i < width; i++)
		for (int j = 0; j < length; j++)
			for (int k = 0; k < height; k++)
				CreateCube(glm::vec3(i * 1.1f, j * 1.1f, k * 1.1f));
}

entt::entity Scene::CreatePlayer(const glm::vec3& position)
{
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

entt::entity Scene::CreateCube(const glm::vec3& position)
{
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

entt::entity Scene::CreateSphere(const glm::vec3& position)
{
	auto entity = m_Registry.create();
	m_Registry.emplace<Transform>(entity, position);
	m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Sphere>(0.5f, 36, 18));
	return entity;
}

entt::entity Scene::CreateBullet(glm::vec3 position, glm::vec3 dir)
{
	auto entity = m_Registry.create();
	m_Registry.emplace<Transform>(entity, GetCamera().Position);
	m_Registry.emplace<Color>(entity, glm::vec4(1.f));
	m_Registry.emplace<Bullet>(entity, position, dir, 0.1f, true);
	m_Registry.emplace<MeshComponent>(entity, std::make_shared<Shapes::Sphere>(0.1f, 36, 18));
	return entity;
}

std::vector<entt::entity> Scene::CreateModelsFromPack(const std::filesystem::path& source)
{
	const auto outDir = source.parent_path() / (source.stem().string() + "_split");
	auto parts = AssetCompiler::CookModelSplit(source.string(), outDir.string());

	std::vector<entt::entity> result;
	result.reserve(parts.size());
	for (auto& part : parts)
		result.push_back(CreateModel(part.path, part.pivot));  // original layout, centered gizmo
	return result;
}

entt::entity Scene::CreateModelFromPack(const std::filesystem::path& source, int index)
{
	const auto outDir = source.parent_path() / (source.stem().string() + "_split");
	auto parts = AssetCompiler::CookModelSplit(source.string(), outDir.string());

	if (index < 0 || static_cast<size_t>(index) >= parts.size()) {
		spdlog::warn("Pack index {} out of range ({} parts)", index, parts.size());
		return entt::null;
	}
	return CreateModel(parts[index].path, parts[index].pivot);
}
entt::entity Scene::CreateTerrain(const TerrainParams& params, const glm::vec3& position)
{
	std::vector<Vertex> vertices;
	std::vector<unsigned> indices;
	BuildTerrainMesh(params, vertices, indices);

	std::vector<Texture> textures;
	if (const Texture* t = TextureCache::Get("assets/textures/grass.png", "texture_diffuse1"))
		textures.push_back(*t);
	else
		textures.push_back(TextureCache::Fallback());

	auto model = std::make_shared<Model>();
	model->meshes.emplace_back(std::move(vertices), std::move(indices), std::move(textures));

	auto wrapper = std::make_shared<ThreadSafeModel>();
	wrapper->SetModel(model);

	auto entity = m_Registry.create();
	m_Registry.emplace<Transform>(entity, position);
	m_Registry.emplace<ModelComponent>(entity, wrapper);
	return entity;
}

entt::entity Scene::CreateModel(const std::string& path, const glm::vec3& position)
{
	auto entity = m_Registry.create();
	m_Registry.emplace<Transform>(entity, position);

	auto modelWrapper = std::make_shared<ThreadSafeModel>();
	m_Registry.emplace<ModelComponent>(entity, modelWrapper);
	modelWrapper->Reset();

	m_Worker->AsyncLoadModel(modelWrapper, path);
	return entity;
}

entt::registry Scene::GetRegistrySnapshot() const
{
	entt::registry snapshot;
	CopyEntities(m_Registry, snapshot);
	CopyAll(SnapshotComponents{}, m_Registry, snapshot);
	return snapshot;
}

void Scene::SetRegistry(const entt::registry& srcReg)
{
	m_Registry.clear();
	CopyEntities(srcReg, m_Registry);
	CopyAll(SnapshotComponents{}, srcReg, m_Registry);
}

using json = nlohmann::json;
void Scene::Save(const std::filesystem::path& filepath)
{
	json sceneJson;
	sceneJson["Models"] = json::array(); // Ensure "Models" is an explicit JSON array

	m_Registry.view<ModelComponent, Transform>().each([&](entt::entity entity, ModelComponent& modelComp, Transform& transform)
		{
			json entityJson;

			// Save Entity ID / Handle
			entityJson["id"] = static_cast<uint32_t>(entity);

			// Save Model Asset Name
			if (modelComp.model) {
				entityJson["modelName"] = modelComp.model->getName();
			}

			// Save Transform
			entityJson["transform"] = {
				{"position", {transform.position.x, transform.position.y, transform.position.z}},
				{"rotation", {transform.rotation.x, transform.rotation.y, transform.rotation.z}},
				{"scale",    {transform.scale.x,    transform.scale.y,    transform.scale.z}}
			};

			// Push this specific entity object into the scene array
			sceneJson["Models"].push_back(entityJson);
		});



	json cameraJson;
	cameraJson["Position"] = { m_Camera.Position.x, m_Camera.Position.y, m_Camera.Position.z };
	cameraJson["Front"] = { m_Camera.Front.x,    m_Camera.Front.y,    m_Camera.Front.z };
	cameraJson["Up"] = { m_Camera.Up.x,       m_Camera.Up.y,       m_Camera.Up.z };
	cameraJson["Right"] = { m_Camera.Right.x,    m_Camera.Right.y,    m_Camera.Right.z };
	cameraJson["WorldUp"] = { m_Camera.WorldUp.x,  m_Camera.WorldUp.y,  m_Camera.WorldUp.z };
	cameraJson["Pitch"] = m_Camera.Pitch;
	cameraJson["Yaw"] = m_Camera.Yaw;

	sceneJson["Camera"] = cameraJson;


	//Scripts
	json attachmentsJson = json::array();  // top-level array

	for (auto& [entity, scripts] : m_Script.objectScripts)
	{
		json entityJson;
		entityJson["entity"] = entity;

		json scriptsArray = json::array();
		for (auto& s : scripts)
		{
			scriptsArray.push_back(s);  // push each script into array
		}

		// Assign scripts array directly to entity object
		entityJson["scripts"] = scriptsArray;

		// Push the entity object into the attachments array
		attachmentsJson.push_back(entityJson);
	}

	// Assign the array to sceneJson
	sceneJson["Attachments"] = attachmentsJson;


	json scriptsJson;
	for (auto& [filepath, script] : m_Script.scripts)
	{
		scriptsJson["Code"] = script.code;
		scriptsJson["Name"] = script.name;


		sceneJson["Scripts"].push_back(scriptsJson);
	}

	for (auto& [path, texture] : m_Textures)
	{
		json textureJson;
		textureJson["name"] = "NAME:";
		textureJson["path"] = path;
		sceneJson["textures"].push_back(textureJson);
	}


	// Entites
	m_Registry.view<Transform>().each([&](entt::entity entity, Transform& trans) {
		json entityJson;
		entityJson["id"] = static_cast<uint32_t>(entity);

		if (m_Registry.any_of<MeshComponent>(entity)) {
			auto& meshComp = m_Registry.get<MeshComponent>(entity);
			if (meshComp.mesh) {
				json meshJson;

				if (auto cube = dynamic_cast<Shapes::Cube*>(meshComp.mesh.get())) {
					meshJson["type"] = "Cube";
					//	meshJson["size"] = cube->size;
				}
				else if (auto sphere = dynamic_cast<Shapes::Sphere*>(meshComp.mesh.get())) {
					meshJson["type"] = "Sphere";
					//	meshJson["radius"] = sphere->radius;
				}

				entityJson["MeshComponent"] = meshJson;
			}
		}


		// Transform
		if (m_Registry.any_of<Transform>(entity)) {
			auto& transform = m_Registry.get<Transform>(entity);
			entityJson["Transform"] = {
				{"position", {transform.position.x, transform.position.y, transform.position.z}},
				{"rotation", {transform.rotation.x, transform.rotation.y, transform.rotation.z}},
				{"scale",    {transform.scale.x,    transform.scale.y,    transform.scale.z}}
			};
		}
		if (m_Registry.any_of<Color>(entity)) {
			auto& color = m_Registry.get<Color>(entity);
			entityJson["Color"] = {
				{"whatColor", {color.value.r, color.value.g, color.value.b,color.value.a}}
			};
		}
		if (m_Registry.any_of<Texture>(entity)) {
			auto& texture = m_Registry.get<MeshComponent>(entity);
			entityJson["Texture"] = texture.mesh.get()->mesh.textures[0].path;
		}


		sceneJson["entities"].push_back(entityJson);
		});



	// Save to file
	std::ofstream file(filepath);
	if (file.is_open()) {
		file << sceneJson.dump(4); // pretty print with 4 spaces
	}
}

void Scene::Load(const std::filesystem::path& filepath)
{
	std::ifstream file(filepath);
	if (!file.is_open()) return;

	json sceneJson;
	file >> sceneJson;

	m_Registry.clear(); // Remove existing entities
	m_Textures.clear();
	m_Script.scripts.clear();
	m_Script.objectScripts.clear();



	for (auto& scriptJson : sceneJson["Scripts"])
	{
		std::string name, code;
		if (scriptJson.contains("Name"))
		{
			auto string = scriptJson["Name"].get<std::string>();
			name = string;
		}
		if (scriptJson.contains("Code"))
		{
			auto string = scriptJson["Code"].get<std::string>();
			code = string;
		}
		m_Script.addScript(name, code);
	}


	for (auto& textureJson : sceneJson["textures"])
	{

		if (textureJson.contains("path"))
		{
			auto stringJson = textureJson["path"].get<std::string>();;
			Texture texture(stringJson, "texture_diffuse");
			m_Textures.insert({ stringJson,texture });
		}
	}

	for (auto& entityJson : sceneJson["entities"]) {
		// Load entity ID from JSON
		entt::entity entity = static_cast<entt::entity>(entityJson["id"].get<std::uint32_t>());

		// Make sure the registry has this entity
		if (!m_Registry.valid(entity))
		{
			m_Registry.create(entity); // create entity with specific ID
		}


		if (entityJson.contains("MeshComponent")) {
			auto& meshJson = entityJson["MeshComponent"];
			MeshComponent meshComp;

			if (meshJson["type"] == "Cube") {
				auto cube = std::make_shared<Shapes::Cube>();
				//	cube->size = meshJson["size"];
				meshComp.mesh = cube;
			}
			else if (meshJson["type"] == "Sphere") {
				auto sphere = std::make_shared<Shapes::Sphere>(0.5f, 36, 18);
				//	sphere->radius = meshJson["radius"];
				meshComp.mesh = sphere;
			}

			m_Registry.emplace<MeshComponent>(entity, meshComp);
		}


		// Transform
		if (entityJson.contains("Transform")) {
			Transform t;
			auto& tJson = entityJson["Transform"];
			t.position = glm::vec3(tJson["position"][0], tJson["position"][1], tJson["position"][2]);
			t.rotation = glm::vec3(tJson["rotation"][0], tJson["rotation"][1], tJson["rotation"][2]);
			t.scale = glm::vec3(tJson["scale"][0], tJson["scale"][1], tJson["scale"][2]);
			m_Registry.emplace<Transform>(entity, t);
		}
		if (entityJson.contains("Color")) {
			Color c;
			auto& tJson = entityJson["Color"];
			c.value = glm::vec4(tJson["whatColor"][0], tJson["whatColor"][1], tJson["whatColor"][2], tJson["whatColor"][3]);
			m_Registry.emplace<Color>(entity, c);
		}



		if (entityJson.contains("Texture")) {
			Texture texture;
			auto strPath = entityJson["Texture"].get<std::string>();
			auto& compp = GetComponent<MeshComponent>(entity);

			texture.LoadFromFile(strPath, "diffuse_texture");
			compp.mesh->mesh.textures.push_back(texture);
			m_Registry.emplace<Texture>(entity);
		}

	}

	const json& attachments = sceneJson["Attachments"];

	for (const auto& entityJson : attachments)
	{
		if (!entityJson.contains("entity") || !entityJson.contains("scripts"))
			continue; // skip invalid entries

		// Convert JSON entity to entt::entity
		entt::entity entity = static_cast<entt::entity>(entityJson["entity"].get<std::uint32_t>());

		const json& scriptsArray = entityJson["scripts"];
		if (!scriptsArray.is_array())
			continue; // scripts should be an array

		std::vector<std::string> scripts;
		for (const auto& s : scriptsArray)
		{
			scripts.push_back(s.get<std::string>());
		}

		m_Script.objectScripts[entity] = scripts;
	}



	if (sceneJson.contains("Models") && sceneJson["Models"].is_array())
	{
		for (const auto& entityJson : sceneJson["Models"])
		{
			if (!entityJson.is_object()) continue;

			// 1. Get the model path / name
			std::string modelPath = entityJson.value("modelName", "");
			if (modelPath.empty()) continue;

			// 2. Read the saved transform coordinates
			glm::vec3 pos(0.0f), rot(0.0f), scale(1.0f);

			if (entityJson.contains("transform"))
			{
				const auto& t = entityJson["transform"];
				pos = glm::vec3(t["position"][0], t["position"][1], t["position"][2]);
				rot = glm::vec3(t["rotation"][0], t["rotation"][1], t["rotation"][2]);
				scale = glm::vec3(t["scale"][0], t["scale"][1], t["scale"][2]);
			}

			// 3. Create the model entity and apply transform
			// (If your CreateModel returns the entt::entity handle)
			entt::entity newEntity = CreateModel(modelPath);

			if (m_Registry.valid(newEntity) && m_Registry.all_of<Transform>(newEntity))
			{
				auto& trans = m_Registry.get<Transform>(newEntity);
				trans.position = pos;
				trans.rotation = rot;
				trans.scale = scale;
			}
		}
	}



	if (sceneJson.contains("Camera"))
	{
		const auto& cameraJson = sceneJson["Camera"];

		m_Camera.Position = glm::vec3(
			cameraJson["Position"][0],
			cameraJson["Position"][1],
			cameraJson["Position"][2]
		);

		m_Camera.Front = glm::vec3(
			cameraJson["Front"][0],
			cameraJson["Front"][1],
			cameraJson["Front"][2]
		);

		m_Camera.Up = glm::vec3(
			cameraJson["Up"][0],
			cameraJson["Up"][1],
			cameraJson["Up"][2]
		);

		m_Camera.Right = glm::vec3(
			cameraJson["Right"][0],
			cameraJson["Right"][1],
			cameraJson["Right"][2]
		);

		m_Camera.WorldUp = glm::vec3(
			cameraJson["WorldUp"][0],
			cameraJson["WorldUp"][1],
			cameraJson["WorldUp"][2]
		);

		m_Camera.Pitch = cameraJson["Pitch"];
		m_Camera.Yaw = cameraJson["Yaw"];

	}

	m_Script.bindTransforms(m_Registry);

}
