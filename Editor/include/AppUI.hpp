#pragma once
#include <imgui.h>
#include "Editor.hpp"
#include <ScriptEditor.hpp>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <shobjidl.h> 
#elif defined(__linux__)
#include <X11/Xlib.h>
// Undefine the most annoying macros
#undef None
#undef Status
#undef Bool
#endif

// Forward declare your app state/settings to keep includes light
struct AppSettings;
class Renderer;
class Scene;
class InputManager;
class WindowManager;
class ScriptEditor;
class NetworkManager;
class AudioManager;
#pragma once

#include <filesystem>
#include <string>
#include <vector>

class FileDialog {
public:
	static struct FileFilter {
		std::wstring name; // e.g. L"Text Files (*.txt)"
		std::wstring spec; // e.g. L"*.txt"
	}m_File;

	static std::filesystem::path OpenFile(
		const std::string& title = "Open File",
		const std::vector<FileFilter>& filters = { { L"All Files (*.*)", L"*.*" } }
	);

	static std::filesystem::path OpenFolder(
		const std::string& title = "Select Folder"
	);

	static std::filesystem::path SaveFile(
		const std::string& title = "Save File",
		const std::string& defaultExtension = "json",
		const std::vector<FileFilter>& filters = { { L"All Files (*.*)", L"*.*" } }
	);
};
struct PanelStates
{
	bool showRenderEcs = true;
	bool showRenderInspectors = true;
	bool showRenderScripts = false;
	bool showRenderObjectInspector = true;
	bool showDrawMenuBar = false;
	bool showDrawNetworkServerPanel = false;
	bool showDrawNetworkClientsPanel = false;
	bool showDrawAudioComponentInspector = false;
};

class AppUI {
public:
	AppUI(std::vector<std::unique_ptr<NetworkManager>>& net) : m_NetworkManager(net) {}
	void Initialize(Scene& p_ActiveScene, Renderer& p_Renderer, WindowManager& p_WindowManagar, std::vector<std::unique_ptr<NetworkManager>>& p_NetworkManager);

	// This is where your 70% of code goes!
	void Update(float);
	void Render();
	void Shutdown();

private:
	// Helper methods to break up the 700 lines into chunks
	void RenderEcs();
	void RenderInspectors();
	void RenderScripts();
	void RenderObjectInspector();
	void DrawMenuBar();
	void DrawNetworkServerPanel();
	void DrawNetworkClientsPanel();
	void DrawAudioComponentInspector(AudioComponent& audio);
	Scene* m_ActiveScene;
	Renderer* m_Renderer;
	InputManager* m_Input;
	WindowManager* m_WindowManager;
	Editor m_Editor;
	ScriptEditor m_Scripts;
	AudioManager* m_AudioManger;

	PanelStates m_States;
	std::vector<std::unique_ptr<NetworkManager>>& m_NetworkManager;
};