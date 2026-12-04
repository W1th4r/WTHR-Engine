#include "AppUI.hpp"
#include "Renderer.hpp"
#include "Scene.hpp"
#include "InputManager.hpp"
#include "WindowManager.hpp"
#include "Application.hpp"
#include <chrono>
#include <glm/gtc/type_ptr.hpp>
#include <NetworkServer.hpp>
#include <NetworkClient.hpp>
#include "imgui.h"
#include "imgui_internal.h"
#include <filesystem>
#include "misc/cpp/imgui_stdlib.h" 
#include <AudioManager.hpp>
#include <windows.h>
#include <shobjidl.h>

std::filesystem::path FileDialog::OpenFile(const std::string& title, const std::vector<FileFilter>& filters) {
	std::filesystem::path resultPath;

	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	bool shouldUninit = SUCCEEDED(hr);

	IFileOpenDialog* pFileOpen = nullptr;
	hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_ALL, IID_IFileOpenDialog, reinterpret_cast<void**>(&pFileOpen));

	if (SUCCEEDED(hr)) {
		std::wstring wTitle(title.begin(), title.end());
		pFileOpen->SetTitle(wTitle.c_str());

		std::vector<COMDLG_FILTERSPEC> comFilters;
		comFilters.reserve(filters.size());
		for (const auto& filter : filters) {
			comFilters.push_back({ filter.name.c_str(), filter.spec.c_str() });
		}

		if (!comFilters.empty()) {
			pFileOpen->SetFileTypes(static_cast<UINT>(comFilters.size()), comFilters.data());
			pFileOpen->SetFileTypeIndex(1);
		}

		hr = pFileOpen->Show(NULL);

		if (SUCCEEDED(hr)) {
			IShellItem* pItem = nullptr;
			hr = pFileOpen->GetResult(&pItem);

			if (SUCCEEDED(hr)) {
				PWSTR pszFilePath = nullptr;
				hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);

				if (SUCCEEDED(hr)) {
					resultPath = pszFilePath; // std::filesystem::path handles WCHAR directly
					CoTaskMemFree(pszFilePath);
				}
				pItem->Release();
			}
		}
		pFileOpen->Release();
	}

	if (shouldUninit) CoUninitialize();
	m_File.name = resultPath;
	return resultPath;
}

std::filesystem::path FileDialog::OpenFolder(const std::string& title) {
	std::filesystem::path resultPath;

	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	bool shouldUninit = SUCCEEDED(hr);

	IFileOpenDialog* pFileOpen = nullptr;
	hr = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_ALL, IID_IFileOpenDialog, reinterpret_cast<void**>(&pFileOpen));

	if (SUCCEEDED(hr)) {
		std::wstring wTitle(title.begin(), title.end());
		pFileOpen->SetTitle(wTitle.c_str());

		// Enable folder selection option
		FILEOPENDIALOGOPTIONS options;
		if (SUCCEEDED(pFileOpen->GetOptions(&options))) {
			pFileOpen->SetOptions(options | FOS_PICKFOLDERS);
		}

		hr = pFileOpen->Show(NULL);

		if (SUCCEEDED(hr)) {
			IShellItem* pItem = nullptr;
			hr = pFileOpen->GetResult(&pItem);

			if (SUCCEEDED(hr)) {
				PWSTR pszFilePath = nullptr;
				hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);

				if (SUCCEEDED(hr)) {
					//TODO add working directroy to explorer panel
					resultPath = pszFilePath;
					CoTaskMemFree(pszFilePath);
				}
				pItem->Release();
			}
		}
		pFileOpen->Release();
	}

	if (shouldUninit) CoUninitialize();
	return resultPath;
}

std::filesystem::path FileDialog::SaveFile(const std::string& title, const std::string& defaultExtension, const std::vector<FileFilter>& filters) {
	std::filesystem::path resultPath;

	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	bool shouldUninit = SUCCEEDED(hr);

	IFileSaveDialog* pFileSave = nullptr;
	hr = CoCreateInstance(CLSID_FileSaveDialog, NULL, CLSCTX_ALL, IID_IFileSaveDialog, reinterpret_cast<void**>(&pFileSave));

	if (SUCCEEDED(hr)) {
		std::wstring wTitle(title.begin(), title.end());
		pFileSave->SetTitle(wTitle.c_str());

		std::wstring wDefExt(defaultExtension.begin(), defaultExtension.end());
		pFileSave->SetDefaultExtension(wDefExt.c_str());

		std::vector<COMDLG_FILTERSPEC> comFilters;
		comFilters.reserve(filters.size());
		for (const auto& filter : filters) {
			comFilters.push_back({ filter.name.c_str(), filter.spec.c_str() });
		}

		if (!comFilters.empty()) {
			pFileSave->SetFileTypes(static_cast<UINT>(comFilters.size()), comFilters.data());
			pFileSave->SetFileTypeIndex(1);
		}

		hr = pFileSave->Show(NULL);

		if (SUCCEEDED(hr)) {
			IShellItem* pItem = nullptr;
			hr = pFileSave->GetResult(&pItem);

			if (SUCCEEDED(hr)) {
				PWSTR pszFilePath = nullptr;
				hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);

				if (SUCCEEDED(hr)) {
					resultPath = pszFilePath;
					m_File.name = resultPath;
					CoTaskMemFree(pszFilePath);
				}
				pItem->Release();
			}
		}
		pFileSave->Release();
	}

	if (shouldUninit) CoUninitialize();
	return resultPath;
}
int nextGroupId = 0; // keep track somewhere in your editor state
static void DrawEntity(entt::registry& registry, entt::entity e, Scene& scene)
{

	ImGuiTreeNodeFlags flags =
		ImGuiTreeNodeFlags_Framed |
		ImGuiTreeNodeFlags_OpenOnArrow |
		ImGuiTreeNodeFlags_DrawLinesFull |
		ImGuiTreeNodeFlags_DefaultOpen;

	bool opened = ImGui::TreeNodeEx(
		(void*)(uint32_t)e,
		flags,
		"Entity %u##%u", // visible text | unique ID
		(uint32_t)e,     // visible number
		(uint32_t)e      // unique ID after ##
	);


	if (opened)
	{

		auto& all_Textures = scene.GetTextures();

		uint32_t entity = (uint32_t)e;
		MeshComponent& meshComp = registry.get<MeshComponent>(e);

		ImGui::Text("Textures");
		if (ImGui::Button(("+ Texture##" + std::to_string((int)entity)).c_str()))
		{
			ImGui::OpenPopup(("Set Texture##" + std::to_string((int)entity)).c_str());
		}
		if (ImGui::BeginPopupModal(("Set Texture##" + std::to_string((int)entity)).c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize))
		{
			static char filepath[256] = "";
			ImGui::InputText("File Path", filepath, IM_ARRAYSIZE(filepath));

			if (ImGui::Button("Load"))
			{
				std::string targetFilename = std::filesystem::path(filepath).filename().string();
				bool found = false;

				// Iterate through the map to find a key whose filename matches our target
				for (auto const& [absPath, textureObj] : all_Textures)
				{
					if (std::filesystem::path(absPath).filename().string() == targetFilename)
					{

						meshComp.mesh->mesh.textures.push_back(textureObj);
						registry.emplace<Texture>(e);

						found = true;
						ImGui::CloseCurrentPopup();
						break;
					}
				}

				if (!found)
				{
					std::cout << "Texture filename not found: " << targetFilename << std::endl;
				}
			}

			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				filepath[0] = '\0';
				ImGui::CloseCurrentPopup();
			}

			ImGui::EndPopup();
			ImGui::SameLine();
		}
		if (ImGui::Button(("- Texture##" + std::to_string((int)entity)).c_str()))
		{
			auto& vecTextures = meshComp.mesh->mesh.textures;
			registry.remove<Texture>(e);
			vecTextures.clear();
		}
		for (auto& texture : meshComp.mesh->mesh.textures)
		{
			// Loop through the map to find the matching Texture
			for (auto& [name, tex] : all_Textures)
			{
				if (tex.id == texture.id) // assuming Texture has a unique 'id' or comparable field
				{
					ImGui::Bullet();
					ImGui::Text("%s", name.c_str());
					break; // stop after finding the first match
				}
			}
		}
		if (registry.any_of<Transform>(e))
		{

			ImGui::Text("Transforms");
			ImGui::DragFloat3("Position", &registry.get<Transform>(e).position.x, 0.1f);
			ImGui::DragFloat3("Scale", &registry.get<Transform>(e).scale.x, 0.1f);
			ImGui::DragFloat3("Rotation", &registry.get<Transform>(e).rotation.x, 0.1f);
		}
		if (registry.any_of<Color>(e))
		{
			ImGui::Text("Color");
			ImGui::ColorEdit4("RGB", &registry.get<Color>(e).value.r);
			if (ImGui::Button("Remove Color"))
			{
				registry.remove<Color>(e);
			}

		}
		else if (ImGui::Button("Add Color"))
		{
			registry.emplace<Color>(e, glm::vec4(1.f));
		}


		if (registry.any_of<Camera>(e))
		{
			ImGui::Text("Camera");
			ImGui::SliderFloat3("Camera", &registry.get<Camera>(e).Position.x, 0, 100);
			if (ImGui::Button("Remove Camera"))
			{
				registry.remove<Camera>(e);
			}
			ImGui::SameLine();
			if (ImGui::Button("Switch to Camera"))
			{
				scene.setCameraType(CameraType::Player);
			}

		}
		else if (ImGui::Button("Add Camera"))
		{
			registry.emplace<Camera>(e, glm::vec4(0.f));
		}





		if (registry.any_of<RigidBody>(e))
		{
			ImGui::Text("RigidBody");
			ImGui::DragFloat3("Position##rigidbody", &registry.get<RigidBody>(e).position.x, 0.01f);
			ImGui::DragFloat3("Velocity", &registry.get<RigidBody>(e).velocity.x, 0.01f);
			ImGui::Checkbox("IsKinematic", &registry.get<RigidBody>(e).isKinematic);
			ImGui::Checkbox("useGravity", &registry.get<RigidBody>(e).useGravity);

			if (ImGui::Button("Remove RigidBody"))
			{
				registry.remove<RigidBody>(e);
			}
		}
		else if (ImGui::Button("Add RigidBody"))
		{
			auto trans = registry.get<Transform>(e).position;

			registry.emplace<RigidBody>(e, RigidBodyDesc(trans));
		}




		if (registry.any_of<Collider>(e))
		{
			ImGui::Text("Collider");
			ImGui::DragFloat3("Position##collider", &registry.get<Collider>(e).offset.x, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat3("Size", &registry.get<Collider>(e).size.x, 0.01f, 0.0f, 1.0f);

			if (ImGui::Button("Remove Collider"))
			{
				registry.remove<Collider>(e);
			}
		}
		else if (ImGui::Button("Add Collider"))
		{
			registry.emplace<Collider>(e, ColliderDesc());
		}

		if (auto group = registry.try_get<GroupComponent>(e))
		{
			ImGui::InputInt("Group", &group->id);
			if (group->id == -1)
				registry.remove<GroupComponent>(e);
		}
		else if (ImGui::Button("Add group"))
		{
			registry.emplace<GroupComponent>(e, /* optional initial id */ 0);
		}

		ImGui::TreePop();
	}
}
FileDialog::FileFilter FileDialog::m_File = FileDialog::FileFilter();


void AppUI::Initialize(Scene& p_ActiveScene, Renderer& p_Renderer, WindowManager& p_WindowManagar, std::vector<std::unique_ptr<NetworkManager>>& p_NetworkManager)
{
	m_NetworkManager = std::move(p_NetworkManager);
	m_ActiveScene = &p_ActiveScene;
	m_Renderer = &p_Renderer;

	m_WindowManager = &p_WindowManagar;

	m_Editor.SetScene(m_ActiveScene);
	m_Scripts.set(&m_ActiveScene->m_Script);

	m_AudioManger = new AudioManager();
	m_AudioManger->Initialize();
}
static entt::entity ent;
static entt::entity clipboard;

void AppUI::Update(float deltaTime)
{
	// 2. Setup Host Window Flags
	ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDocking
		| ImGuiWindowFlags_NoTitleBar
		| ImGuiWindowFlags_NoCollapse
		| ImGuiWindowFlags_NoResize
		| ImGuiWindowFlags_NoMove
		| ImGuiWindowFlags_NoBringToFrontOnFocus
		| ImGuiWindowFlags_NoNavFocus
		| ImGuiWindowFlags_NoBackground; // Lets OpenGL show through host window
	m_AudioManger->Update(m_ActiveScene->GetRegistry());

	ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::SetNextWindowViewport(viewport->ID);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

	// 3. Begin Host Window
	ImGui::Begin("DockSpace Host", nullptr, window_flags);
	ImGui::PopStyleVar(3);

	ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
	ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_PassthruCentralNode;

	// 4. Build Layout IF IT DOES NOT EXIST YET
	if (ImGui::DockBuilderGetNode(dockspace_id) == nullptr)
	{
		ImGui::DockBuilderRemoveNode(dockspace_id); // Clear previous
		ImGui::DockBuilderAddNode(dockspace_id, dockspace_flags | ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspace_id, viewport->WorkSize);

		ImGuiID dock_main_id = dockspace_id;

		// 1. Primary Splits
		ImGuiID dock_id_left = ImGui::DockBuilderSplitNode(dock_main_id, ImGuiDir_Left, 0.20f, nullptr, &dock_main_id);
		ImGuiID dock_id_right = ImGui::DockBuilderSplitNode(dock_main_id, ImGuiDir_Right, 0.25f, nullptr, &dock_main_id);
		ImGuiID dock_id_bottom = ImGui::DockBuilderSplitNode(dock_main_id, ImGuiDir_Down, 0.25f, nullptr, &dock_main_id);

		// 2. Sub-split the LEFT column into Top and Bottom halves!
		ImGuiID dock_id_left_bottom = 0;
		ImGuiID dock_id_left_top = ImGui::DockBuilderSplitNode(dock_id_left, ImGuiDir_Up, 0.15f, nullptr, &dock_id_left_bottom);

		// 2. Sub-split the BOTTOm column into LEFT and RIGHT halves!
		ImGuiID dock_id_bottom_left = 0;
		ImGuiID dock_id_bottom_right = ImGui::DockBuilderSplitNode(dock_id_bottom, ImGuiDir_Left, 0.50f, nullptr, &dock_id_bottom_left);


		// 3. Dock Windows into their distinct sub-nodes
		ImGui::DockBuilderDockWindow("Environment Settings", dock_id_left_top);    // Top half
		ImGui::DockBuilderDockWindow("ECS", dock_id_left_bottom);                 // Bottom half
		ImGui::DockBuilderDockWindow("Properties Inspector", dock_id_left_bottom);

		ImGui::DockBuilderDockWindow("Network Clients Control Panel", dock_id_right);
		ImGui::DockBuilderDockWindow("Network Server Control Panel", dock_id_bottom);


		ImGui::DockBuilderDockWindow("Models", dock_id_bottom_left);
		ImGui::DockBuilderDockWindow("Textures", dock_id_bottom_right);

		ImGui::DockBuilderFinish(dockspace_id);

		// CRITICAL: Leave dock_main_id empty so OpenGL shows through the center!

		ImGui::DockBuilderFinish(dockspace_id);
	}

	// 5. Submit the DockSpace Node
	ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);

	ImGui::End(); // End "DockSpace Host"
	// Don't forget to call ImGui::End() for "DockSpace Window" where appropriate!
	Render();
	auto& registry = m_ActiveScene->GetRegistry();


	if (m_ActiveScene->GetCameraType() == CameraType::Editor)
	{
		float speedMultiplier = 1.0f;
		// Check if Left or Right Shift is held
		speedMultiplier = 10.f;
		if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
			glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS)
		{
			speedMultiplier *= 2.0f; // 100% base + 200% added = 300% total (3x speed)
		}
		float finalDelta = deltaTime * speedMultiplier;

		if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_W) == GLFW_PRESS)
			m_ActiveScene->GetCamera().ProcessKeyboard(FORWARD, finalDelta);
		if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_S) == GLFW_PRESS)
			m_ActiveScene->GetCamera().ProcessKeyboard(BACKWARD, finalDelta);
		if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_A) == GLFW_PRESS)
			m_ActiveScene->GetCamera().ProcessKeyboard(LEFT, finalDelta);
		if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_D) == GLFW_PRESS)
			m_ActiveScene->GetCamera().ProcessKeyboard(RIGHT, finalDelta);
	}


	if (m_ActiveScene->GetCameraType() == CameraType::Editor)
	{
		static bool s_isDragging = false;
		bool isLeftMouseDown = m_Input->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_1);

		if (isLeftMouseDown)
		{
			if (!s_isDragging)
			{
				s_isDragging = true;
				double x, y;
				glfwGetCursorPos(m_WindowManager->GetWindow(), &x, &y);
				m_Renderer->HandlePickingClick(*m_ActiveScene, x, y, ent);

			}
			else
			{
				double x, y;
				glfwGetCursorPos(m_WindowManager->GetWindow(), &x, &y);
				m_Renderer->RenderPicking(*m_ActiveScene, x, y);
			}
		}
		else
		{
			s_isDragging = false;
		}
	}
	else if (m_ActiveScene->GetCameraType() == CameraType::Player)
	{
		if (m_Input->IsMouseButtonPressed(GLFW_MOUSE_BUTTON_1))
		{
			//shoot bullet
		//	m_ActiveScene->CreateBullet();
		}
	}


	auto cameras = registry.view<Camera, Transform>();
	cameras.each([&](auto entity, Camera& camera, Transform& transform) {
		camera.Position = transform.position;
		});


	static bool firstMouse = false;
	static double lastX;
	static double lastY;
	if (m_Input->IsKeyPressed(GLFW_KEY_ESCAPE))
	{
		Application::isFocused = !Application::isFocused;

		if (Application::isFocused)
		{
			double xpos, ypos;
			glfwGetCursorPos(m_WindowManager->GetWindow(), &xpos, &ypos);
			lastX = static_cast<float>(xpos);
			lastY = static_cast<float>(ypos);
			firstMouse = true; // reset to avoid huge jump
		}
	}

	if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_DELETE) == GLFW_PRESS)
	{
		if (registry.valid(ent)) // optional: check if entity is valid
		{
			registry.destroy(ent); // deletes the entity and all its components
			ent = entt::null;     // reset your selected entity if needed
		}
	}

	if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_Q) == GLFW_PRESS)
	{
		m_Renderer->gizmoType = ImGuizmo::OPERATION::TRANSLATE;
	}
	else if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_W) == GLFW_PRESS)
	{
		m_Renderer->gizmoType = ImGuizmo::OPERATION::ROTATE;
	}
	else if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_E) == GLFW_PRESS)
	{
		m_Renderer->gizmoType = ImGuizmo::OPERATION::SCALE;
	}
	else if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_R) == GLFW_PRESS)
	{
		m_Renderer->gizmoType = ImGuizmo::OPERATION::SCALEU; // uniform scale
	}


	if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_1) == GLFW_PRESS)
	{
		m_ActiveScene->setCameraType(CameraType::Editor);
	}
	else if (glfwGetKey(m_WindowManager->GetWindow(), GLFW_KEY_2) == GLFW_PRESS)
	{
		m_ActiveScene->setCameraType(CameraType::Player);
	}

	if (Application::isFocused)
	{
		double xposIn, yposIn;
		glfwGetCursorPos(m_WindowManager->GetWindow(), &xposIn, &yposIn);
		float xpos = static_cast<float>(xposIn);
		float ypos = static_cast<float>(yposIn);

		if (firstMouse)
		{
			lastX = xpos;
			lastY = ypos;
			firstMouse = false;
		}

		float xoffset = xpos - lastX;
		float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top

		lastX = xpos;
		lastY = ypos;

		m_ActiveScene->GetCamera().ProcessMouseMovement(xoffset, yoffset);

		glfwSetInputMode(m_WindowManager->GetWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	}
	else
	{
		glfwSetInputMode(m_WindowManager->GetWindow(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
	}




	ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoScrollbar |
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoBringToFrontOnFocus |
		ImGuiWindowFlags_NoBackground;

	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->Pos);
	ImGui::SetNextWindowSize(ImGui::GetMainViewport()->Size);

	ImGui::Begin("GizmoOverlay", nullptr, flags);

	if (ImGui::BeginPopupContextWindow("Context"))
	{
		if (ImGui::BeginMenu("Spawn"))
		{
			if (ImGui::BeginMenu("Shapes"))
			{
				if (ImGui::BeginMenu("Cube"))
				{
					if (ImGui::MenuItem("Single")) m_ActiveScene->CreateCube();
					if (ImGui::MenuItem("Grid 10x10x10")) m_ActiveScene->CreateCubeGrid(10, 10, 10);
					if (ImGui::MenuItem("Grid 10x10x1")) m_ActiveScene->CreateCubeGrid(10, 1, 10);

					ImGui::EndMenu();
				}

				if (ImGui::BeginMenu("Sphere"))
				{
					if (ImGui::MenuItem("Single")) m_ActiveScene->CreateSphere();
					ImGui::EndMenu();
				}

				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Entities"))
			{
				if (ImGui::MenuItem("Player")) m_ActiveScene->CreatePlayer();

				ImGui::EndMenu();
			}

			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Manipulate"))
		{
			if (ImGui::MenuItem("Duplicate Entity")) {

				entt::entity copy = registry.create();
				for (auto&& [id, storage] : registry.storage()) {
					// 3. If the source entity has this component, copy it to the new entity
					if (storage.contains(ent)) {
						storage.push(copy, storage.value(ent));
					}
				}
				auto& trans = registry.get<Transform>(copy);
				trans.position += glm::vec3(0.0f, 1.0f, 0.0f); // Offset the copied entity's position
			}

			if (ImGui::BeginMenu("Copy"))
			{
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Paste"))
			{
				ImGui::EndMenu();
			}
			ImGui::EndMenu();

		}
		ImGui::EndPopup();
	}


	// Get the current window size
	ImVec2 windowSize = ImGui::GetContentRegionAvail(); // available size in the window

	// Calculate the size of the button
	ImVec2 buttonSize = ImVec2(100, 0); // width 100, height 0 (automatic)

	// Set cursor X to center the button
	ImGui::SetCursorPosX((windowSize.x - buttonSize.x) * 0.5f);
	// Position it neatly at the top of the content area (using standard window padding)
	ImGui::SetCursorPosY(ImGui::GetStyle().WindowPadding.y * 3);

	// Draw button
	if (ImGui::Button("Play", buttonSize)) {
		m_Editor.Play();
		m_ActiveScene->m_Script.restartScripts();
	}
	ImGui::SameLine();
	if (ImGui::Button("Stop", buttonSize)) {

		m_Editor.Stop();

	}
	ImGui::SameLine();
	if (ImGui::Button("Pause", buttonSize)) {

		m_Editor.Pause();
	}
	ImGui::SetCursorPosX(ImGui::GetWindowSize().x / 2);
	bool l_isPlaying = m_Editor.IsPlaying();
	if (l_isPlaying)
		ImGui::Text("Scene is playing");
	else ImGui::Text("Scene is stopped");
}

void AppUI::Render()
{
	this->DrawMenuBar();
	if (m_States.showRenderEcs) this->RenderEcs();
	if (m_States.showRenderInspectors) this->RenderInspectors();
	if (m_States.showRenderScripts) this->RenderScripts();
	if (m_States.showRenderObjectInspector) this->RenderObjectInspector();
	if (m_States.showDrawNetworkServerPanel) this->DrawNetworkServerPanel();
	if (m_States.showDrawNetworkClientsPanel) this->DrawNetworkClientsPanel();
	if ((uint32_t)ent != 0)
	{
		entt::registry& reg = m_ActiveScene->GetRegistry();
		if (m_ActiveScene->HasComponent<AudioComponent>(ent))
		{
			AudioComponent& comp = m_ActiveScene->GetComponent<AudioComponent>(ent);
			DrawAudioComponentInspector(comp);

		}
	}
}

void AppUI::RenderEcs()
{
	auto& registry = m_ActiveScene->GetRegistry();
	std::filesystem::path path = std::filesystem::current_path().concat("\\Default.sce");

	ImGui::Begin("Environment Settings", &m_States.showRenderEcs);
	{
		ImGui::TextDisabled("Global Lighting (The Sun)");

		// Control direction vector via drag sliders
		static float dir[3] = { -0.2f, -1.0f, -0.3f };
		if (ImGui::DragFloat3("Sun Direction", dir, 0.01f, -1.0f, 1.0f)) {
			m_Renderer->SetSunDirection(glm::vec3(dir[0], dir[1], dir[2]));
		}

		// Color Pickers for Light Properties
		static glm::vec3 ambient = m_Renderer->GetSunAmbient();
		if (ImGui::ColorEdit3("Ambient Intensity", &ambient.r)) {
			m_Renderer->SetSunAmbient(ambient);
		}

		static glm::vec3 diffuse = m_Renderer->GetSunDiffuse();
		if (ImGui::ColorEdit3("Sun Color (Diffuse)", &diffuse.r)) {
			m_Renderer->SetSunDiffuse(diffuse);
		}
	}
	ImGui::End();
	ImGui::Begin("ECS");
	if (FileDialog::m_File.name.size() != 0)
	{
		ImGui::Text("File Name: \n%s", std::filesystem::path(FileDialog::m_File.name).string().c_str());
	}
	if (ImGui::Button("Open"))
	{
		auto path = FileDialog::OpenFile();
		m_ActiveScene->Load(path);
	}
	ImGui::SameLine(); // Put next button on the same row
	if (ImGui::Button("Save"))
	{
		auto path = FileDialog::SaveFile();
		m_ActiveScene->Save(path);

	}

	ImGui::SameLine(); // Put next button on the same row

	if (ImGui::Button("Clear"))
	{
		registry.clear();
		registry = entt::registry();
	}


	ImGui::Separator();


	if (ImGui::Button("+ Entity"))
	{
		m_ActiveScene->CreateCube();
	}

	ImGui::SameLine(); // Put next button on the same row

	if (ImGui::Button("- Entity"))
	{
		if (registry.valid(ent)) // optional: check if entity is valid
		{
			registry.destroy(ent); // deletes the entity and all its components
			ent = entt::null;     // reset your selected entity if needed
		}
	}
	// Persistent state
	static int a = 0, b = 0;
	static int nextGroupId = 0;

	if (ImGui::Button("Group"))
	{
		ImGui::OpenPopup("Group what"); // <-- open once when button is clicked
	}

	// Now draw the modal outside the button
	if (ImGui::BeginPopupModal("Group what", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		// Input numbers
		ImGui::InputInt("From", &a);
		ImGui::InputInt("To", &b);

		// Buttons
		if (ImGui::Button("OK", ImVec2(120, 0)))
		{
			if (a > b) std::swap(a, b);
			int groupId = nextGroupId++;

			// Assign entities in range [a,b] to the group
			registry.view<MeshComponent>().each([&](auto e, MeshComponent& mesh) {
				uint32_t id = (uint32_t)e;
				if (id >= a && id <= b)
				{
					if (registry.any_of<GroupComponent>(e))
						registry.get<GroupComponent>(e).id = groupId;
					else
						registry.emplace<GroupComponent>(e, groupId);
				}
				});

			ImGui::CloseCurrentPopup(); // close modal
		}

		ImGui::SameLine();
		if (ImGui::Button("Cancel", ImVec2(120, 0)))
		{
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}


	ImGui::Separator();


	if (ImGui::TreeNode("Scene Hierarchy"))
	{
		std::unordered_map<int, std::vector<entt::entity>> groups;

		// Collect group members
		registry.view<GroupComponent>().each([&](auto e, auto& g) {
			groups[g.id].push_back(e);
			});

		// Draw groups
		for (auto& [groupId, members] : groups)
		{
			ImGuiTreeNodeFlags groupFlags =
				ImGuiTreeNodeFlags_DefaultOpen |
				ImGuiTreeNodeFlags_DrawLinesFull |
				ImGuiTreeNodeFlags_SpanAvailWidth |
				ImGuiTreeNodeFlags_OpenOnArrow |
				ImGuiTreeNodeFlags_OpenOnDoubleClick;

			bool groupOpened = ImGui::TreeNodeEx(
				(void*)(intptr_t)(groupId + 0x100000), // offset to differentiate groups
				groupFlags,
				"Group##%u",
				groupId
			);
			if (groupOpened)
			{

				// Ensure it has the components
				// Draw ImGui sliders for the master
				static RigidBody rb = (RigidBodyDesc());
				static Collider col = (ColliderDesc());
				static Color color = Color(glm::vec4(1.f));
				static Transform trans;

				// Check if any member is missing a component
				bool anyMissingRigidBody = false;
				bool anyMissingCollider = false;
				bool anyMissingColor = false;

				for (auto e : members)
				{
					if (!registry.any_of<RigidBody>(e)) anyMissingRigidBody = true;
					if (!registry.any_of<Collider>(e)) anyMissingCollider = true;
					if (!registry.any_of<Color>(e)) anyMissingColor = true;
				}

				// Render buttons if something is missing
				if (anyMissingRigidBody && ImGui::Button("Add RigidBody to missing members"))
				{
					for (auto e : members)
					{
						if (!registry.any_of<RigidBody>(e))
						{
							registry.emplace<RigidBody>(e, RigidBodyDesc(registry.get<Transform>(e).position)); // use current group master values

						}
					}
				}

				if (anyMissingCollider && ImGui::Button("Add Collider to missing members"))
				{
					for (auto e : members)
					{
						if (!registry.any_of<Collider>(e))
							registry.emplace<Collider>(e, col); // use current group master values
					}
				}
				if (anyMissingColor && ImGui::Button("Add Color to missing members"))
				{
					for (auto e : members)
					{
						if (!registry.any_of<Color>(e))
							registry.emplace<Color>(e, color); // use current group master values
					}
				}

				// Draw sliders for group master values
				ImGui::Checkbox("useGravity", &rb.useGravity);
				ImGui::Checkbox("isKinematic", &rb.isKinematic);
				ImGui::SliderFloat3("Position", &trans.position.x, -1.f, 1.f);
				ImGui::ColorEdit4("Color", &color.value.r);
				//	ImGui::DragFloat3("Group RigidBody", &rb.position.x, 0.1f);
				//	ImGui::DragFloat3("Group Collider", &col.size.x, 0.1f);

					// Propagate to all members that already have the components
				static Transform lastT;

				for (auto e : members)
				{
					if (registry.any_of<Transform>(e))
					{
						if (lastT.position != trans.position)
						{

							registry.get<Transform>(e).position = registry.get<Transform>(e).position + trans.position;

						}
					}
					if (registry.any_of<RigidBody>(e))
					{
						registry.get<RigidBody>(e).useGravity = rb.useGravity;
					}
					if (registry.any_of<Color>(e))
					{
						registry.get<Color>(e).value = color.value;
					}

					if (registry.any_of<Collider>(e))
					{

					}
				}
				lastT = trans;

				// Draw members WITHOUT indentation
				ImGui::PushStyleColor(ImGuiCol_Header, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
				ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
				ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));


				for (auto e : members)
					DrawEntity(registry, e, *m_ActiveScene);

				ImGui::PopStyleColor(3);

				ImGui::TreePop();
			}
		}

		// Draw entities without a group (no indentation)
		registry.view<MeshComponent>(entt::exclude<GroupComponent>).each([&](auto e, MeshComponent& mesh) {
			DrawEntity(registry, e, *m_ActiveScene);
			});

		ImGui::TreePop();
	}








	//MODEL COMPONENTS
	registry.view<ModelComponent, Transform>().each([&](auto entity, auto& modelComp, auto& transform) {
		ImGui::Text("Current Components for entity %d", (int)entity); // optional display


		if (registry.any_of<Transform>(entity))
		{
			ImGui::Text("Transforms");
			// Encode entity into ID by using "##" suffix
	// Create unique labels using "##" + entity ID
			std::string posLabel = "Position##" + std::to_string((uint32_t)entity);
			std::string scaleLabel = "Scale##" + std::to_string((uint32_t)entity);
			std::string rotLabel = "Rotation##" + std::to_string((uint32_t)entity);

			// Position
			ImGui::DragFloat3(posLabel.c_str(), &transform.position.x);

			// Scale
			ImGui::DragFloat3(scaleLabel.c_str(), &transform.scale.x);

			// Rotation
			ImGui::SliderFloat3(rotLabel.c_str(), &transform.rotation.x, -360.0f, 360.0f);

		}

		if (registry.any_of<ModelComponent>(entity))
		{
			ImGui::Text("ModelComponent");
		}
		});

	ImGui::End();


}

void AppUI::RenderInspectors()
{
	auto& registry = m_ActiveScene->GetRegistry();
	std::filesystem::path path = std::filesystem::current_path().concat("\\Default.sce");

	ImGui::Begin("Textures", &m_States.showRenderInspectors);

	auto& m_Textures = m_ActiveScene->GetTextures();
	static std::string currentTextureKey;

	for (auto& [name, tex] : m_Textures)
	{
		ImGui::Text("Current Texture: %s", name.c_str());
		ImGui::Text("Current Texture Name: %s", std::filesystem::path(name).stem().string().c_str());

		if (ImGui::Button("Remove texture"))
		{
			auto it = std::find_if(m_Textures.begin(), m_Textures.end(), [&](const auto& temp) {
				return temp.first == name;
				});

			if (it != m_Textures.end())
			{
				m_Textures.erase(it);
				break; // Stops the loop immediately to prevent a crash
			}
		}

		// Display thumbnail if you have OpenGL ID
		if (tex.id != 0) // assuming Texture struct has 'id' as GPU handle
		{
			ImVec2 size = ImVec2(128, 128);
			ImGui::Image((void*)(intptr_t)tex.id, size, ImVec2(0, 1), ImVec2(1, 0));
			ImGui::SameLine();
		}
	}



	// Button to open file path popup
	if (ImGui::Button("Load Texture"))
	{
		std::filesystem::path filepath = FileDialog::OpenFile();
		//	ImGui::OpenPopup("Load Texture");
		if (filepath.empty())
		{
			spdlog::error("Failed to load texture or canceled by usser");
		}
		else
		{

			Texture texture(filepath.string(), "texture_diffuse");

			m_Textures.insert({ filepath.string(), texture });




			currentTextureKey = filepath.string();

		}

	}

	if (ImGui::BeginPopupModal("Textures", NULL, ImGuiWindowFlags_AlwaysAutoResize))
	{
		static char filepath[256] = "";
		ImGui::InputText("File Path", filepath, IM_ARRAYSIZE(filepath));

		if (ImGui::Button("Load"))
		{
			std::string pathStr = filepath;
			if (!pathStr.empty())
			{
				// Call your background loader here:
				// Texture tex = LoadTexture(filepath);
				// m_Textures[pathStr] = tex;
				Texture texture(filepath, "texture_diffuse");

				m_Textures.insert({ filepath, texture });

				// Optionally set it as current
				currentTextureKey = pathStr;

				filepath[0] = '\0';
				ImGui::CloseCurrentPopup();
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			filepath[0] = '\0';
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	ImGui::End();
	static int index = -1;
	ImGui::Begin("Models");
	ImGui::InputInt("Model from pack", &index);
	if (ImGui::Button("Load terrain"))
	{
		m_ActiveScene->CreateTerrain(TerrainParams(), glm::vec3(0));
	}
	if (ImGui::Button("Load Pack"))
	{
		std::filesystem::path filePath;
		filePath = std::filesystem::current_path() / "models" / "TreesV2" / "trees9.obj";
		if (!std::filesystem::exists(filePath)) spdlog::error("File path doesn't exist!");
		m_ActiveScene->CreateModelFromPack(filePath, index);
	}
	if (ImGui::Button(("Load Model")))
	{
		std::filesystem::path filepath = FileDialog::OpenFile();
		if (filepath.empty())
			spdlog::error("Failed to load model or canceled by user");
		else
			m_ActiveScene->CreateModel(filepath.string(), glm::vec4(1.0f));
	}
	if (ImGui::BeginPopupModal(("Load Model"), NULL, ImGuiWindowFlags_AlwaysAutoResize))
	{
		static char filepath[256] = "";
		ImGui::InputText("File Path", filepath, IM_ARRAYSIZE(filepath));

		if (ImGui::Button("Load"))
		{
			std::string pathStr = filepath;

			m_ActiveScene->CreateModel(filepath, glm::vec4(1.0f));
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();
		if (ImGui::Button("Cancel"))
		{
			filepath[0] = '\0';
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	registry.view<Transform, ModelComponent>().each([&](auto entity, Transform& t, ModelComponent& mc) {
		// Use a unique ID for each entity header
		std::string label = "Entity: " + std::to_string(static_cast<uint32_t>(entity));

		if (ImGui::CollapsingHeader(label.c_str())) {
			ImGui::Indent();

			// --- SECTION: THUMBNAIL & BASIC INFO ---
			// Assuming your model has a GetThumbnail() returning an ImTextureID
			// If you don't have one yet, this is where the placeholder goes
			ImVec2 thumbSize(64, 64);
			if (mc.model->GetThumbnail()) {
				// Standard: ImVec2(0,0), ImVec2(1,1)
// Flipped:  ImVec2(0,1), ImVec2(1,0)
				ImGui::Image(
					(ImTextureID)(intptr_t)mc.model->GetThumbnail(),
					ImVec2(64, 64),
					ImVec2(0, 1), // Top-left UV
					ImVec2(1, 0)  // Bottom-right UV
				);
				ImGui::SameLine();
			}

			ImGui::BeginGroup();
			ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Model Data");
			ImGui::Text("File Size: %d Mb", mc.model->m_FileSize);

			// Status with color
			bool loaded = mc.model->IsLoaded();
			ImGui::Text("Status: "); ImGui::SameLine();
			ImGui::TextColored(loaded ? ImVec4(0, 1, 0, 1) : ImVec4(1, 0, 0, 1),
				loaded ? "LOADED" : "PENDING");
			ImGui::Spacing();

			// Action Controls
			if (loaded) {
				// Red styling for destructive action
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.15f, 0.15f, 1.0f));
				ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.8f, 0.2f, 0.2f, 1.0f));

				if (ImGui::Button("Unload Model")) {
					mc.model->Reset(); // Free GPU/CPU buffers
					if (registry.valid(entity)) // optional: check if entityity is valid
					{
						registry.destroy(entity); // deletes the entity and all its components
					}
				}
				if (ImGui::IsItemHovered()) {
					ImGui::SetTooltip("Frees mesh and texture memory from RAM/VRAM.");
				}

				ImGui::SameLine();
				if (ImGui::Button("Detach Asset")) {
					mc.model = nullptr; // Unbind from component
				}
				if (ImGui::IsItemHovered()) {
					ImGui::SetTooltip("Removes this model assignment from the current entity.");
				}

				ImGui::PopStyleColor(2);
			}
			else {
				if (ImGui::Button("Reload Model")) {
					mc.model->Reload();
				}
			}
			ImGui::EndGroup();

			ImGui::Separator();

			if (ImGui::BeginTable("TransformTable", 2)) {
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::Text("Position");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f, %.2f, %.2f", t.position.x, t.position.y, t.position.z);

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0); ImGui::Text("Scale");
				ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f, %.2f, %.2f", t.scale.x, t.scale.y, t.scale.z);

				ImGui::EndTable();
			}

			ImGui::SeparatorText("Performance");
			if (registry.valid(entity))
			{
				ImGui::Text("Load Time: %.3f s", mc.model->m_LoadTime.count());
				ImGui::TextDisabled("Ptr: %p", mc.model.get());
			}

			ImGui::Unindent();
			ImGui::Spacing();
		}
		});

	ImGui::End();
}

void AppUI::RenderScripts()
{
	auto& registry = m_ActiveScene->GetRegistry();
	m_Scripts.draw(registry, *m_ActiveScene);
	m_Scripts.drawDebugPanel(registry);
}

void AppUI::RenderObjectInspector()
{
	ImGui::Begin("Properties Inspector", &m_States.showRenderObjectInspector, ImGuiWindowFlags_NoCollapse);
	auto& m_SelectedEntity = ent;
	if (m_SelectedEntity == entt::null || !m_ActiveScene->GetRegistry().valid(m_SelectedEntity))
	{
		// Empty state with icon and message
		ImVec2 windowSize = ImGui::GetContentRegionAvail();
		ImGui::SetCursorPosY(windowSize.y * 0.4f);

		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
		ImGui::SetCursorPosX((windowSize.x - ImGui::CalcTextSize("󰉍 No Entity Selected").x) * 0.5f);
		ImGui::Text("󰉍 No Entity Selected");
		ImGui::SetCursorPosX((windowSize.x - ImGui::CalcTextSize("Select an entity in the Scene Hierarchy").x) * 0.5f);
		ImGui::TextDisabled("Select an entity in the Scene Hierarchy");
		ImGui::PopStyleColor();

		ImGui::End();
		return;
	}

	auto& registry = m_ActiveScene->GetRegistry();

	// --- ENTITY HEADER WITH ICON AND STATUS ---
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.15f, 0.15f, 0.15f, 1.0f));
	ImGui::BeginChild("EntityHeader", ImVec2(0, 48), true, ImGuiWindowFlags_NoScrollbar);

	ImGui::SetCursorPos(ImVec2(8, 8));
	ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[0]); // Assuming you have a larger font loaded
	ImGui::Text("󰈸"); // Entity icon
	ImGui::PopFont();

	ImGui::SameLine(40);
	ImGui::BeginGroup();
	ImGui::Text("Entity %d", (uint32_t)m_SelectedEntity);

	auto GetDeterministicColor = [](std::string_view text, float alpha = 0.6f) {
		uint32_t hash = 2166136261u;
		for (char c : text) {
			hash ^= static_cast<uint32_t>(c);
			hash *= 16777619u;
		}
		float r = static_cast<float>((hash & 0xFF0000) >> 16) / 255.0f;
		float g = static_cast<float>((hash & 0x00FF00) >> 8) / 255.0f;
		float b = static_cast<float>(hash & 0x0000FF) / 255.0f;
		return ImVec4(r, g, b, alpha);
		};


	// Tag/Badge for entity type
	if (registry.any_of<Camera>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("Camera"));
		ImGui::SmallButton("Camera");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<RigidBody>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("RigidBody"));
		ImGui::SmallButton("Physics");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<Material>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("Material"));
		ImGui::SmallButton("Material");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<PointLight>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("PointLight"));
		ImGui::SmallButton("PointLight");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<Color>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("Color"));
		ImGui::SmallButton("Color");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<Texture>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("Texture"));
		ImGui::SmallButton("Texture");
		ImGui::PopStyleColor();
	}
	if (registry.any_of<AudioComponent>(m_SelectedEntity)) {
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, GetDeterministicColor("Audio"));
		ImGui::SmallButton("Audio");
		ImGui::PopStyleColor();
	}

	ImGui::TextDisabled("Entity ID: %d | Active", (uint32_t)m_SelectedEntity);
	ImGui::EndGroup();

	ImGui::EndChild();
	ImGui::PopStyleColor();

	ImGui::Separator();
	ImGui::Spacing();

	// --- SCROLLABLE COMPONENTS AREA ---
	ImGui::BeginChild("ComponentsArea", ImVec2(0, -(ImGui::GetFrameHeightWithSpacing() + 8)), true);

	// --- 1. TRANSFORM COMPONENT (ALWAYS FIRST, ALWAYS VISIBLE) ---
	if (registry.any_of<Transform>(m_SelectedEntity))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));

		// Collapsible header with component icon and context menu
		bool transformOpen = ImGui::CollapsingHeader("󰄤 Transform", ImGuiTreeNodeFlags_DefaultOpen);

		// Component toolbar (hamburger menu for remove/reset)
		ImGui::SameLine(ImGui::GetWindowWidth() - 40);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		if (ImGui::SmallButton("󰍎###TransformMenu")) {
			ImGui::OpenPopup("TransformContextMenu");
		}
		ImGui::PopStyleColor();

		if (ImGui::BeginPopup("TransformContextMenu")) {
			if (ImGui::MenuItem("Reset Position")) {
				auto& t = registry.get<Transform>(m_SelectedEntity);
				t.position = glm::vec3(0.0f);
			}
			if (ImGui::MenuItem("Reset Rotation")) {
				auto& t = registry.get<Transform>(m_SelectedEntity);
				t.rotation = glm::vec3(0.0f);
			}
			if (ImGui::MenuItem("Reset Scale")) {
				auto& t = registry.get<Transform>(m_SelectedEntity);
				t.scale = glm::vec3(1.0f);
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Remove Component", nullptr, false, false)) {
				// Can't remove transform - disabled
			}
			ImGui::EndPopup();
		}

		if (transformOpen)
		{
			ImGui::Indent(8);

			auto& t = registry.get<Transform>(m_SelectedEntity);

			// Position with better layout and reset buttons
			ImGui::PushID("TransformPos");
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Position");
			ImGui::SameLine(80);

			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - 60);
			float pos[3] = { t.position.x, t.position.y, t.position.z };
			if (ImGui::DragFloat3("##pos", pos, 0.1f, 0.0f, 0.0f, "%.2f")) {
				t.position = glm::vec3(pos[0], pos[1], pos[2]);
			}
			ImGui::PopItemWidth();

			ImGui::SameLine();
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
			if (ImGui::SmallButton("R##resetPos")) {
				t.position = glm::vec3(0.0f);
			}
			ImGui::PopStyleColor();
			ImGui::PopID();

			// Rotation
			ImGui::PushID("TransformRot");
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Rotation");
			ImGui::SameLine(80);

			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - 60);
			float rot[3] = { t.rotation.x, t.rotation.y, t.rotation.z };
			if (ImGui::DragFloat3("##rot", rot, 1.0f, -360.0f, 360.0f, "%.1f°")) {
				t.rotation = glm::vec3(rot[0], rot[1], rot[2]);
			}
			ImGui::PopItemWidth();

			ImGui::SameLine();
			if (ImGui::SmallButton("R##resetRot")) {
				t.rotation = glm::vec3(0.0f);
			}
			ImGui::PopID();

			// Scale
			ImGui::PushID("TransformScale");
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Scale   ");
			ImGui::SameLine(80);

			ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - 60);
			float scale[3] = { t.scale.x, t.scale.y, t.scale.z };
			if (ImGui::DragFloat3("##scale", scale, 0.1f, 0.01f, 100.0f, "%.2f")) {
				t.scale = glm::vec3(scale[0], scale[1], scale[2]);
			}
			ImGui::PopItemWidth();

			ImGui::SameLine();
			if (ImGui::SmallButton("R##resetScale")) {
				t.scale = glm::vec3(1.0f);
			}
			ImGui::PopID();

			ImGui::Unindent(8);
			ImGui::Spacing();
		}

		ImGui::PopStyleVar();
	}

	// --- 2. MATERIAL COMPONENT (MODERN CARD STYLE) ---
	if (registry.any_of<MeshComponent, ModelComponent>(m_SelectedEntity))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));

		bool materialOpen = ImGui::CollapsingHeader("󰜫 Material", ImGuiTreeNodeFlags_DefaultOpen);

		// Component toolbar
		ImGui::SameLine(ImGui::GetWindowWidth() - 40);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		if (ImGui::SmallButton("󰍎###MaterialMenu")) {
			ImGui::OpenPopup("MaterialContextMenu");
		}
		ImGui::PopStyleColor();

		if (ImGui::BeginPopup("MaterialContextMenu")) {
			if (ImGui::MenuItem("Clear Textures")) {
				if (registry.any_of<MeshComponent>(m_SelectedEntity)) {
					auto& meshComp = registry.get<MeshComponent>(m_SelectedEntity);
					meshComp.mesh->mesh.textures.clear();
				}
			}
			if (ImGui::MenuItem("Remove Component", nullptr, false, false)) {
				registry.remove<MeshComponent>(m_SelectedEntity);
			}
			ImGui::EndPopup();
		}

		if (materialOpen)
		{
			ImGui::Indent(8);

			auto& textures = m_ActiveScene->GetTextures();

			// Material preview card
			ImGui::BeginChild("MaterialPreview", ImVec2(0, 150), true, ImGuiWindowFlags_NoScrollbar);

			// Left side - texture preview
			ImGui::BeginGroup();
			ImVec2 previewSize = ImVec2(100, 100);
			ImGui::InvisibleButton("##PreviewDrop", previewSize);

			if (ImGui::BeginDragDropTarget()) {
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_PATH")) {
					const char* path = (const char*)payload->Data;
					// Handle texture drop
				}
				ImGui::EndDragDropTarget();
			}

			// Draw preview box with texture if available
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			ImVec2 previewPos = ImGui::GetItemRectMin();

			// Checkerboard background
			drawList->AddRectFilled(previewPos, ImVec2(previewPos.x + previewSize.x, previewPos.y + previewSize.y), IM_COL32(60, 60, 60, 255));
			for (int i = 0; i < 4; i++) {
				for (int j = 0; j < 4; j++) {
					if ((i + j) % 2 == 0) {
						ImVec2 p1(previewPos.x + i * 25, previewPos.y + j * 25);
						ImVec2 p2(p1.x + 25, p1.y + 25);
						drawList->AddRectFilled(p1, p2, IM_COL32(80, 80, 80, 255));
					}
				}
			}

			// Show texture if available
			if (registry.any_of<MeshComponent>(m_SelectedEntity)) {
				auto& meshComp = registry.get<MeshComponent>(m_SelectedEntity);
				if (!meshComp.mesh->mesh.textures.empty()) {
					auto& tex = meshComp.mesh->mesh.textures[0];
					// Draw texture here if you have the ID
					drawList->AddImage((void*)(intptr_t)tex.id, previewPos, ImVec2(previewPos.x + previewSize.x, previewPos.y + previewSize.y));
				}
			}

			ImGui::SameLine(120);

			// Right side - material properties
			ImGui::BeginGroup();
			ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "Diffuse Map");
			ImGui::Spacing();

			// Texture dropdown with preview
			std::string currentTexture = "None"; // try to see if entt first has a texture
			if (registry.any_of<MeshComponent>(m_SelectedEntity)) {
				auto& meshComp = registry.get<MeshComponent>(m_SelectedEntity);
				auto& applied = meshComp.mesh->mesh.textures;
				if (applied.size() != 0) {
					for (auto& [path, tex] : textures)
					{
						if (tex.id == applied[applied.size() - 1].id) {
							currentTexture = std::filesystem::path(path).filename().string();
						}
					}
				}
			}

			if (ImGui::BeginCombo("##TextureSelect", currentTexture.c_str(), ImGuiComboFlags_HeightLarge))
			{
				if (ImGui::Selectable("None", currentTexture == "None")) {
					currentTexture = "None";
					// Clear textures
					if (registry.any_of<MeshComponent>(m_SelectedEntity)) {
						auto& meshComp = registry.get<MeshComponent>(m_SelectedEntity);
						meshComp.mesh->mesh.textures.clear();
						if (registry.any_of<Texture>(m_SelectedEntity))
						{
							registry.remove<Texture>(m_SelectedEntity);
						}
					}
				}

				ImGui::Separator();

				for (auto& [path, tex] : textures)
				{
					std::string filename = std::filesystem::path(path).filename().string();
					bool isSelected = (currentTexture == filename);

					if (ImGui::Selectable(filename.c_str(), isSelected)) {
						currentTexture = filename;
						// Apply texture to entity
						if (registry.any_of<MeshComponent>(m_SelectedEntity)) {
							auto& meshComp = registry.get<MeshComponent>(m_SelectedEntity);
							meshComp.mesh->mesh.textures.push_back(tex);
							if (!registry.any_of<Texture>(m_SelectedEntity))
							{
								registry.emplace<Texture>(m_SelectedEntity);
							}
						}
					}
					if (isSelected) ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			ImGui::Spacing();

			if (registry.any_of<Material>(m_SelectedEntity)) {
				Material& material = registry.get<Material>(m_SelectedEntity);

				uint32_t minValue = 0;
				uint32_t maxValue = 100;
				uint32_t diffuse_id = 0;
				if (registry.any_of<Texture>(m_SelectedEntity)) {
					auto& enttt = registry.get<MeshComponent>(m_SelectedEntity);
					diffuse_id = enttt.mesh->mesh.textures[0].id;
				}
				ImGui::SetNextItemWidth(150);
				ImGui::Text("Diffuse id is %d", static_cast<int>(diffuse_id));

				ImGui::SetNextItemWidth(150);
				ImGui::SliderScalar("Shininess", ImGuiDataType_U32, &material.shininess, &minValue, &maxValue);
				ImGui::SetNextItemWidth(150);
				ImGui::SliderScalar("Specular", ImGuiDataType_U32, &material.specular, &minValue, &maxValue);
			}

			ImGui::EndGroup();
			ImGui::EndGroup();

			ImGui::EndChild();

			ImGui::Unindent(8);
			ImGui::Spacing();
		}

		ImGui::PopStyleVar();
	}

	// --- 3. PHYSICS SECTION WITH MODERN TOGGLES ---
	if (registry.any_of<RigidBody>(m_SelectedEntity))
	{
		bool physicsOpen = ImGui::CollapsingHeader("󰊤 Physics", ImGuiTreeNodeFlags_DefaultOpen);

		// Component toolbar
		ImGui::SameLine(ImGui::GetWindowWidth() - 40);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		if (ImGui::SmallButton("󰍎###PhysicsMenu")) {
			ImGui::OpenPopup("PhysicsContextMenu");
		}
		ImGui::PopStyleColor();

		if (ImGui::BeginPopup("PhysicsContextMenu")) {
			if (ImGui::MenuItem("Remove Component")) {
				registry.remove<RigidBody>(m_SelectedEntity);
			}
			ImGui::EndPopup();
		}

		if (physicsOpen)
		{
			ImGui::Indent(8);

			auto& rb = registry.get<RigidBody>(m_SelectedEntity);

			// Modern toggle switches
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Gravity");
			ImGui::SameLine(120);

			// Custom toggle style
			ImGui::PushStyleColor(ImGuiCol_Button, rb.useGravity ? ImVec4(0.2f, 0.6f, 0.2f, 1.0f) : ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
			if (ImGui::Button(rb.useGravity ? "ON" : "OFF", ImVec2(50, 0))) {
				rb.useGravity = !rb.useGravity;
			}
			ImGui::PopStyleColor();

			ImGui::AlignTextToFramePadding();
			ImGui::Text("Kinematic");
			ImGui::SameLine(120);

			ImGui::PushStyleColor(ImGuiCol_Button, rb.isKinematic ? ImVec4(0.2f, 0.6f, 0.2f, 1.0f) : ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
			if (ImGui::Button(rb.isKinematic ? "ON" : "OFF", ImVec2(50, 0))) {
				rb.isKinematic = !rb.isKinematic;
			}
			ImGui::PopStyleColor();

			// Mass property
			float* mass = nullptr;
			if (registry.any_of<RigidBody>(m_SelectedEntity))
			{
				RigidBody& body = registry.get<RigidBody>(m_SelectedEntity);
				mass = &body.mass;
			}
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Mass");
			ImGui::SameLine(120);
			ImGui::SetNextItemWidth(150);
			if (mass == nullptr)
				ImGui::Text("Mass was a nullpointer");
			else
				ImGui::DragFloat("##mass", mass, 0.1f, 0.01f, 1000.0f, "%.2f kg");

			ImGui::Unindent(8);
			ImGui::Spacing();
		}
	}

	// --- 4. CAMERA COMPONENT ---
	if (registry.any_of<Camera>(m_SelectedEntity))
	{
		bool cameraOpen = ImGui::CollapsingHeader("󰀙 Camera", ImGuiTreeNodeFlags_DefaultOpen);

		ImGui::SameLine(ImGui::GetWindowWidth() - 40);
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		if (ImGui::SmallButton("󰍎###CameraMenu")) {
			ImGui::OpenPopup("CameraContextMenu");
		}
		ImGui::PopStyleColor();

		if (ImGui::BeginPopup("CameraContextMenu")) {
			if (ImGui::MenuItem("Set as Main Camera")) {
				m_ActiveScene->setCameraType(CameraType::Player);
			}
			if (ImGui::MenuItem("Remove Component")) {
				registry.remove<Camera>(m_SelectedEntity);
			}
			ImGui::EndPopup();
		}

		if (cameraOpen)
		{
			ImGui::Indent(8);

			auto& cam = registry.get<Camera>(m_SelectedEntity);

			// Camera presets
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Preset");
			ImGui::SameLine(80);

			if (ImGui::Button("Perspective", ImVec2(90, 0))) {
				// Set perspective
			}
			ImGui::SameLine();
			if (ImGui::Button("Orthographic", ImVec2(90, 0))) {
				// Set orthographic
			}

			// FOV slider
			static float fov = 60.0f;
			ImGui::AlignTextToFramePadding();
			ImGui::Text("FOV");
			ImGui::SameLine(80);
			ImGui::SetNextItemWidth(150);
			ImGui::SliderFloat("##fov", &fov, 10.0f, 120.0f, "%.1f°");

			// Clipping planes
			static float nearPlane = 0.1f;
			static float farPlane = 1000.0f;
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Clipping");
			ImGui::SameLine(80);
			ImGui::SetNextItemWidth(70);
			ImGui::DragFloat("Near", &nearPlane, 0.01f, 0.01f, 10.0f, "%.2f");
			ImGui::SameLine();
			ImGui::SetNextItemWidth(70);
			ImGui::DragFloat("Far", &farPlane, 1.0f, 10.0f, 10000.0f, "%.1f");

			ImGui::Unindent(8);
			ImGui::Spacing();
		}
	}
	if (registry.any_of<PointLight>(m_SelectedEntity))
	{
		bool lightOpen = ImGui::CollapsingHeader("󰛨 Point Light", ImGuiTreeNodeFlags_DefaultOpen);

		// Context Menu / Delete Button logic...
		// (Keep your same context menu button layout here)

		if (lightOpen)
		{
			ImGui::Indent(8);
			auto& light = registry.get<PointLight>(m_SelectedEntity);

			// 1. Color (Single color picker is way cleaner for point lights than separate ambient/diffuse/specular)
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Color");
			ImGui::SameLine(90);
			ImGui::ColorEdit3("##ptColor", glm::value_ptr(light.color), ImGuiColorEditFlags_NoInputs);

			// 2. Intensity
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Intensity");
			ImGui::SameLine(90);
			ImGui::SetNextItemWidth(150);
			ImGui::DragFloat("##ptIntensity", &light.intensity, 0.1f, 0.0f, 100.0f, "%.1f");

			ImGui::SeparatorText("Attenuation Falloff");

			// 3. Linear Falloff
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Linear");
			ImGui::SameLine(90);
			ImGui::SetNextItemWidth(150);
			ImGui::DragFloat("##ptLinear", &light.linear, 0.001f, 0.0f, 1.0f, "%.4f");

			// 4. Quadratic Falloff
			ImGui::AlignTextToFramePadding();
			ImGui::Text("Quadratic");
			ImGui::SameLine(90);
			ImGui::SetNextItemWidth(150);
			ImGui::DragFloat("##ptQuadratic", &light.quadratic, 0.0001f, 0.0f, 1.0f, "%.5f");

			ImGui::Unindent(8);
			ImGui::Spacing();
		}
	}
	ImGui::EndChild();

	// --- 5. ADD COMPONENT BUTTON (MODERN FLOATING STYLE) ---
	ImGui::Separator();
	ImGui::SetCursorPosX((ImGui::GetWindowWidth() - 150) * 0.5f);

	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.8f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.3f, 0.6f, 0.9f, 1.0f));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.1f, 0.4f, 0.7f, 1.0f));

	if (ImGui::Button("+ Add Component", ImVec2(150, 28))) {
		ImGui::OpenPopup("AddComponentPopup");
	}

	ImGui::PopStyleColor(3);

	// Modern component search popup
	if (ImGui::BeginPopup("AddComponentPopup"))
	{
		ImGui::Text("Search Components");
		ImGui::Separator();

		static char searchBuffer[128] = "";
		ImGui::InputText("##search", searchBuffer, IM_ARRAYSIZE(searchBuffer));

		ImGui::Separator();

		// Component categories
		if (ImGui::BeginMenu("Rendering")) {
			if (ImGui::MenuItem("Material"))
			{
				if (!registry.any_of<Material>(m_SelectedEntity)) {
					registry.emplace<Material>(m_SelectedEntity);
				}
			}
			if (ImGui::MenuItem("Model")) {}
			if (ImGui::MenuItem("PointLight"))
			{
				if (!registry.any_of<PointLight>(m_SelectedEntity)) {
					registry.emplace<PointLight>(m_SelectedEntity);
				}
			}
			if (ImGui::MenuItem("Audio"))
			{
				if (!registry.any_of<AudioComponent>(m_SelectedEntity)) {
					registry.emplace<AudioComponent>(m_SelectedEntity);
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Physics")) {
			if (ImGui::MenuItem("RigidBody")) {
				if (!registry.any_of<RigidBody>(m_SelectedEntity)) {
					auto trans = registry.get<Transform>(m_SelectedEntity).position;
					registry.emplace<RigidBody>(m_SelectedEntity, RigidBodyDesc(trans));
				}
			}
			if (ImGui::MenuItem("Collider")) {
				if (!registry.any_of<Collider>(m_SelectedEntity)) {
					registry.emplace<Collider>(m_SelectedEntity, ColliderDesc());
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Camera")) {
			if (ImGui::MenuItem("Camera")) {
				if (!registry.any_of<Camera>(m_SelectedEntity)) {
					registry.emplace<Camera>(m_SelectedEntity, glm::vec4(0.f));
				}
			}
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Effects")) {
			if (ImGui::MenuItem("Color")) {
				if (!registry.any_of<Color>(m_SelectedEntity)) {
					registry.emplace<Color>(m_SelectedEntity, glm::vec4(0.f));
				}
			}
			ImGui::EndMenu();
		}

		ImGui::EndPopup();
	}

	ImGui::End();
}

void AppUI::DrawMenuBar()
{
	if (ImGui::BeginMainMenuBar())
	{
		if (ImGui::BeginMenu("File"))
		{
			if (ImGui::MenuItem("New Scene", "Ctrl+N")) {
				m_ActiveScene->GetRegistry().clear();
				// Reset scene defaults here
			}

			if (ImGui::MenuItem("Open Scene...", "Ctrl+O")) {
				std::filesystem::path path = FileDialog::OpenFile(); // Assuming this opens a .sce
				if (!path.empty()) m_ActiveScene->Load(path);
			}

			if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
				// You previously used "Default.sce", better to use a path variable
				std::filesystem::path path = std::filesystem::current_path() / "Default.sce";
				m_ActiveScene->Save(path);
			}

			ImGui::Separator();

			if (ImGui::MenuItem("Import Model...")) {
				std::filesystem::path filepath = FileDialog::OpenFile();
				if (!filepath.empty()) {
					m_ActiveScene->CreateModel(filepath.string(), glm::vec4(1.0f));
				}
			}

			ImGui::Separator();

			if (ImGui::MenuItem("Exit", "Alt+F4")) {
				// Trigger application close (e.g., glfwSetWindowShouldClose)
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Edit"))
		{
			if (ImGui::MenuItem("Undo", "Ctrl+Z", false, false)) {} // Placeholder
			if (ImGui::MenuItem("Redo", "Ctrl+Y", false, false)) {} // Placeholder

			ImGui::Separator();

			if (ImGui::MenuItem("Clear Registry")) {
				m_ActiveScene->GetRegistry().clear();
			}

			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("View"))
		{
			// Menu Options
			ImGui::MenuItem("ECS Panel", nullptr, &m_States.showRenderEcs);
			ImGui::MenuItem("Inspectors Panel", nullptr, &m_States.showRenderInspectors);
			ImGui::MenuItem("Object Inspector", nullptr, &m_States.showRenderObjectInspector);
			ImGui::MenuItem("Audio Inspector", nullptr, &m_States.showDrawAudioComponentInspector);
			ImGui::MenuItem("Scripts Panel", nullptr, &m_States.showRenderScripts);

			ImGui::Separator(); // Adds a subtle visual divider

			ImGui::MenuItem("Network Server Panel", nullptr, &m_States.showDrawNetworkServerPanel);
			ImGui::MenuItem("Network Clients Panel", nullptr, &m_States.showDrawNetworkClientsPanel);

			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Help"))
		{
			if (ImGui::MenuItem("About")) { /* Show a modal or version info */ }
			ImGui::EndMenu();
		}

		// Quick Stats on the far right
		float width = ImGui::GetWindowWidth();
		ImGui::SetCursorPosX(width - 150);
		ImGui::TextDisabled("%.1f FPS", ImGui::GetIO().Framerate);

		ImGui::EndMainMenuBar();
	}
}
void AppUI::DrawNetworkServerPanel()
{
	NetworkServer* networkManager = nullptr;
	if (!m_NetworkManager.empty() && m_NetworkManager[0])
	{
		networkManager = static_cast<NetworkServer*>(m_NetworkManager[0].get());
	}
	ImGui::Begin("Network Server Control Panel", &m_States.showDrawNetworkServerPanel);

	// --- SECTION 1: SERVER CONFIGURATION & LIFE CYCLE ---
	static int port = 7777;
	static char hostAddress[64] = "127.0.0.1"; // Blank defaults to "0.0.0.0" (all interfaces)

	if (networkManager && networkManager->IsRunning()) // Assuming you add an IsRunning() bool to your manager
	{
		ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "SERVER STATUS: ONLINE");
		ImGui::SameLine();
		if (ImGui::Button("Shutdown Server", ImVec2(-1, 0)))
		{
			networkManager->Stop();
		}
	}
	else
	{
		ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "SERVER STATUS: OFFLINE");

		ImGui::InputText("Host IP", hostAddress, IM_ARRAYSIZE(hostAddress));
		ImGui::InputInt("Port", &port);

		if (ImGui::Button("Launch Server", ImVec2(-1, 0)))
		{
			// Allocate the server if the unique_ptr is currently null
			if (!networkManager)
			{
				m_NetworkManager.resize(1);
				m_NetworkManager[0] = std::make_unique<NetworkServer>();
				networkManager = static_cast<NetworkServer*>(m_NetworkManager[0].get());
			}

			networkManager->Start(hostAddress, port);
		}
	}

	ImGui::Separator();

	// Early out if server isn't running to keep the layout clean
	if (!networkManager || !networkManager->IsRunning())
	{
		ImGui::TextDisabled("Launch the server to view stats and active connections.");
		ImGui::End();
		return;
	}

	// --- SECTION 2: LIVE BROADCAST ---
	ImGui::Text("Global Broadcast");
	static char broadcastBuffer[256] = "";
	ImGui::InputText("##msg", broadcastBuffer, IM_ARRAYSIZE(broadcastBuffer));
	ImGui::SameLine();
	if (ImGui::Button("Broadcast"))
	{
		if (std::strlen(broadcastBuffer) > 0)
		{
			uint32_t typeID = 999; // Custom text/chat TypeID
			networkManager->Broadcast(typeID, broadcastBuffer);
			std::memset(broadcastBuffer, 0, IM_ARRAYSIZE(broadcastBuffer)); // Clear buffer
		}
	}

	ImGui::Separator();

	// --- SECTION 3: CONNECTED CLIENTS TABLE ---
	ImGui::Text("Connected Clients");

	// Note: To display individual clients cleanly, you may want to expose a way 
	// to get a list of active IDs from your NetworkServer (e.g., server->GetActiveClientIDs())
	if (ImGui::BeginTable("ClientsTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
	{
		ImGui::TableSetupColumn("Connection ID", ImGuiTableColumnFlags_WidthFixed, 100.0f);
		ImGui::TableSetupColumn("Status", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, 120.0f);
		ImGui::TableHeadersRow();

		// Hardcoded example row loops (replace with your server loop using actual IDs)
		for (ConnectionID id : networkManager->GetActiveClientIDs()) {

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("ID: %llu", id);

			ImGui::TableSetColumnIndex(1);
			ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Connected & Syncing");

			ImGui::TableSetColumnIndex(2);

			// Using ### creates a unique ID string while only displaying "Kick Client"
			// Format string creates: "Kick Client###KickClientID_1"
			ImGui::PushID(static_cast<int>(id));
			if (ImGui::Button(std::format("Kick Client###KickClientID_{}", id).c_str()))
			{
				networkManager->DisconnectClient(id);
			}
			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	ImGui::End();
}
void AppUI::DrawNetworkClientsPanel()
{
	ImGui::Begin("Network Clients Control Panel", &m_States.showDrawNetworkClientsPanel);

	// --- CONFIGURATION DEFAULTS ---
	static int targetPort = 7777;
	static char targetHost[64] = "127.0.0.1";

	ImGui::Text("Global Target Settings:");
	ImGui::InputText("Target Host IP", targetHost, IM_ARRAYSIZE(targetHost));
	ImGui::InputInt("Target Port", &targetPort);

	if (ImGui::Button("Add New Client Slot", ImVec2(-1, 0)))
	{
		m_NetworkManager.push_back(nullptr);
	}

	ImGui::Separator();

	if (m_NetworkManager.size() <= 1)
	{
		ImGui::TextDisabled("No clients available. Click 'Add New Client Slot' above.");
		ImGui::End();
		return;
	}

	// --- PERSISTENT STATE PER CLIENT SLOT ---
	struct ClientUIState {
		char messageBuffer[256] = "";
		int customTypeID = 1;
	};
	// This map will keep unique state per loop index across frame updates
	static std::unordered_map<size_t, ClientUIState> s_ClientUiStates;

	for (size_t i = 1; i < m_NetworkManager.size(); ++i)
	{
		auto& clientManager = m_NetworkManager[i];

		ImGui::PushID(static_cast<int>(i));

		char clientLabel[32];
		std::snprintf(clientLabel, sizeof(clientLabel), "Client #%zu Slots", i);

		if (ImGui::CollapsingHeader(clientLabel, ImGuiTreeNodeFlags_DefaultOpen))
		{
			NetworkClient* client = clientManager ? static_cast<NetworkClient*>(clientManager.get()) : nullptr;
			bool isConnected = client && client->IsConnected();

			if (isConnected)
			{
				ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "STATUS: CONNECTED");
				ImGui::SameLine();
				if (ImGui::Button("Disconnect"))
				{
					client->Stop();
				}
			}
			else
			{
				ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "STATUS: DISCONNECTED");
				ImGui::SameLine();
				if (ImGui::Button("Connect to Server"))
				{
					if (!clientManager)
					{
						clientManager = std::make_unique<NetworkClient>();
						client = static_cast<NetworkClient*>(clientManager.get());
					}
					client->Start(targetHost, targetPort);
				}
			}

			ImGui::SameLine();
			if (ImGui::Button("Remove Slot"))
			{
				if (clientManager)
				{
					clientManager->Stop();
				}
				clientManager.reset();
				s_ClientUiStates.erase(i); // Wipe state out of our UI storage
			}

			// --- DATA TRANSMISSION SECTION ---
			if (isConnected)
			{
				ImGui::Indent();

				// Fetch or create the unique state block for this specific loop index
				ClientUIState& uiState = s_ClientUiStates[i];

				ImGui::SetNextItemWidth(120.0f);
				ImGui::InputInt("TypeID", &uiState.customTypeID);
				ImGui::SameLine();

				ImGui::SetNextItemWidth(250.0f);
				std::string inputTag = "##msg" + std::to_string(i);
				ImGui::InputText(inputTag.c_str(), uiState.messageBuffer, IM_ARRAYSIZE(uiState.messageBuffer));

				ImGui::SameLine();
				if (ImGui::Button("Send Packet"))
				{
					size_t msgLen = std::strlen(uiState.messageBuffer);
					if (msgLen > 0)
					{
						// Using your clean refactored string_view API variant!
						client->Send(
							static_cast<uint32_t>(uiState.customTypeID),
							std::string_view(uiState.messageBuffer, msgLen)
						);

						// Clear only this client's field buffer text cleanly
						std::memset(uiState.messageBuffer, 0, IM_ARRAYSIZE(uiState.messageBuffer));
					}
				}

				ImGui::Unindent();
			}
		}

		ImGui::Separator();
		ImGui::PopID();
	}

	ImGui::End();
}

void AppUI::DrawAudioComponentInspector(AudioComponent& audio) {
	ImGui::Begin("Audio Component");
	if (ImGui::CollapsingHeader("Audio", ImGuiTreeNodeFlags_DefaultOpen)) {

		// --- 1. Resource Reference ---
		ImGui::TextUnformatted("Audio Resource");

		// Input text for std::string path
		ImGui::InputText("Asset Path", &audio.assetPath);

		// Drag-and-Drop Target (assuming you drag files from an Asset Browser)
		if (ImGui::BeginDragDropTarget()) {
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("CONTENT_BROWSER_ITEM")) {
				const char* path = static_cast<const char*>(payload->Data);
				audio.assetPath = path;
			}
			ImGui::EndDragDropTarget();
		}

		ImGui::Separator();

		// --- 2. Dynamic Controls ---
		ImGui::TextUnformatted("Playback Controls");

		// Slider for volume with soft bounds [0.0, 1.0], but allows typing higher values
		ImGui::SliderFloat("Volume", &audio.volume, 0.0f, 1.0f, "%.2f");

		// Pitch control (typical range 0.1x to 3.0x speed)
		ImGui::SliderFloat("Pitch", &audio.pitch, 0.1f, 3.0f, "%.2f");

		ImGui::Checkbox("Looping", &audio.isLooping);
		ImGui::SameLine();
		ImGui::Checkbox("Spatial (3D)", &audio.isSpatial);

		// --- 3. Spatial Settings (Only shown if spatial audio is enabled) ---
		if (audio.isSpatial) {
			if (ImGui::TreeNodeEx("3D Attenuation Settings", ImGuiTreeNodeFlags_DefaultOpen)) {

				ImGui::DragFloat("Min Distance", &audio.minDistance, 0.1f, 0.0f, audio.maxDistance, "%.1f m");
				if (ImGui::IsItemHovered()) {
					ImGui::SetTooltip("Distance at which volume starts to attenuate.");
				}

				ImGui::DragFloat("Max Distance", &audio.maxDistance, 0.5f, audio.minDistance, 1000.0f, "%.1f m");
				if (ImGui::IsItemHovered()) {
					ImGui::SetTooltip("Distance beyond which sound becomes silent.");
				}

				// Validation safeguard
				if (audio.minDistance > audio.maxDistance) {
					audio.minDistance = audio.maxDistance;
				}

				ImGui::TreePop();
			}
		}

		ImGui::Separator();

		// --- 4. Playback Commands & Live Status ---
		ImGui::TextUnformatted("Live Status & Preview");

		// Status indicator LED/Text
		if (audio.isPlaying) {
			ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "● Playing");
		}
		else if (audio.isPaused) {
			ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.2f, 1.0f), "⏸ Paused");
		}
		else {
			ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "■ Stopped");
		}

		// Preview Control Buttons
		ImGui::BeginDisabled(audio.assetPath.empty()); // Disable buttons if no asset is assigned

		if (ImGui::Button("Play Preview")) {
			audio.playRequested = true;
			audio.stopRequested = false;
			//	m_AudioManger->PlaySound(audio.assetPath);


		}

		ImGui::SameLine();

		if (ImGui::Button("Stop")) {
			audio.stopRequested = true;
			audio.playRequested = false;
		}

		ImGui::EndDisabled();
	}
	ImGui::End();
}
