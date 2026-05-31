// SC_Keybinds - ImGui Edition
// Modern UI for Star Citizen keybind management

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include <map>
#include <fstream>
#include <regex>
#include <commdlg.h>

#include "Keybind_Functions.h"
#include "DirectInputCapture.h"

// DirectX11 globals
static ID3D11Device*            g_pd3dDevice = nullptr;
static ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
static IDXGISwapChain*          g_pSwapChain = nullptr;
static bool                     g_SwapChainOccluded = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;

// Background texture
static ID3D11ShaderResourceView* g_backgroundTexture = nullptr;

// Master catalog entry structure
struct MasterCatalogEntry {
	std::string stableId;        // e.g., "on_foot.movement.move_forward"
	std::string normalizedToken;  // e.g., "move_forward"
	std::string contextId;        // e.g., "on_foot"
	std::string context;          // e.g., "On Foot"
	std::string categoryId;       // e.g., "movement"
	std::string category;         // e.g., "Movement"
	std::string actionName;       // e.g., "v_eject" (actual SC action name)
	std::string description;      // e.g., "Eject" (display name)
	std::string mode;             // e.g., "press", "hold", "toggle"
	std::string actionMap;        // e.g., "seat_general" (actual SC actionmap)
	std::string defaultBinding;   // e.g., "W", "kb1_w"
};

// Grouping structure for UI display
struct CategoryGroup {
	std::string displayName;      // e.g., "On Foot - Movement"
	std::vector<MasterCatalogEntry*> entries;
	bool isExpanded = false;
};

// Status message
static std::string g_statusMessage = "";
static float g_statusMessageTime = 0.0f;
static const float g_statusMessageDuration = 3.0f;

// App state
static sc_keybinds::KeybindProfile g_profile;
static sc_keybinds::LocalSettings g_settings;
static std::vector<sc_keybinds::ActionBinding> g_filteredActions;
static sc_keybinds::ActionBinding* g_selectedAction = nullptr;
static MasterCatalogEntry* g_selectedCatalogEntry = nullptr; // Track selected catalog entry for unbound actions
static char g_searchBuffer[256] = "";
static char g_capturedInput[128] = "";
static std::string g_capturedInputId; // Raw input ID for binding
static bool g_isCapturing = false;
static bool g_isListening = false; // Listen mode - find what key is bound to
static std::unique_ptr<DirectInputCapture> g_directInput;

// Axis modifiers for captured input (only used when capturing axis inputs)
static sc_keybinds::AxisModifiers g_capturedAxisModifiers;

// Highlight animation state
static sc_keybinds::ActionBinding* g_highlightedAction = nullptr;
static float g_highlightStartTime = 0.0f;
static const float g_highlightDuration = 1.5f; // Duration in seconds

// Conflict resolution state
static bool g_showConflictDialog = false;
static std::vector<sc_keybinds::ActionBinding*> g_conflictedActions;
static std::string g_conflictInputId;

// Welcome dialog state
static bool g_showWelcomeDialog = true;
static bool g_welcomePopupOpened = false;
static bool g_profileLoaded = false;
static int g_frameCount = 0;
static bool g_needsUIRefresh = false;  // Trigger UI data rebuild when profile changes

// Navigation state (set by Listen mode to navigate to action's context/category)
std::string g_navigationContext = "";
std::string g_navigationCategory = "";

// Master catalog - stores all possible actions from master_catalog_correlated.xml
static std::vector<MasterCatalogEntry> g_masterCatalog;

// Device name registry for friendly display
static std::vector<std::string> g_deviceNames;

// Forward declarations
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// ImGui functions
void InitializeImGuiStyle();
void RenderUI();
void LoadBackgroundTexture(const char* filename);

// Helper functions
void RefreshActionList();
void OnCapturedInput(const DirectInputCapture::InputEvent& evt);
bool LoadMasterCatalog(const std::string& catalogPath);
std::string MapContextToActionMap(const std::string& contextId);

// Main entry point
int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
					 _In_opt_ HINSTANCE hPrevInstance,
					 _In_ LPWSTR    lpCmdLine,
					 _In_ int       nCmdShow)
{
	// Create application window
	WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"SC_Keybinds", nullptr };
	::RegisterClassExW(&wc);
	HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Star Citizen Keybind Manager", WS_OVERLAPPEDWINDOW, 100, 100, 1280, 800, nullptr, nullptr, wc.hInstance, nullptr);

	// Initialize Direct3D
	if (!CreateDeviceD3D(hwnd))
	{
		CleanupDeviceD3D();
		::UnregisterClassW(wc.lpszClassName, wc.hInstance);
		return 1;
	}

	// Show the window
	::ShowWindow(hwnd, SW_SHOWDEFAULT);
	::UpdateWindow(hwnd);

	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO(); (void)io;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	// Docking requires defining IMGUI_HAS_DOCK in imconfig.h
	// io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

	// Setup Platform/Renderer backends
	ImGui_ImplWin32_Init(hwnd);
	ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

	// Setup style
	InitializeImGuiStyle();

	// Initialize DirectInput
	g_directInput = std::make_unique<DirectInputCapture>();
	g_directInput->Initialize(hwnd);
	g_directInput->EnumerateDevices();

	// Populate device name registry for friendly display
	g_deviceNames = g_directInput->GetDeviceNames();

	// Start capture callback
	if (g_directInput->GetDeviceCount() > 0)
	{
		g_directInput->StartCapture(OnCapturedInput);
	}

	// Load settings and keybinds
	std::string settingsPath = "SC_Keybinds.settings.ini";
	if (!sc_keybinds::LoadLocalSettings(settingsPath, &g_settings))
	{
		const char* defaultFolder = sc_keybinds::KeybindProfile::DefaultMappingsFolder();
		if (defaultFolder)
		{
			g_settings.mappingsFolder = defaultFolder;
		}
	}

	// Get the EXE directory
	char exePath[MAX_PATH];
	GetModuleFileNameA(NULL, exePath, MAX_PATH);
	std::string exeDir = exePath;
	size_t lastSlash = exeDir.find_last_of("\\/");
	if (lastSlash != std::string::npos)
	{
		exeDir = exeDir.substr(0, lastSlash);
	}

	// Load master catalog (custom XML format with ALL possible SC actions)
	std::string catalogPath = exeDir + "\\master_catalog_correlated.xml";
	bool catalogLoaded = LoadMasterCatalog(catalogPath);
	int catalogCount = (int)g_masterCatalog.size();

	// Debug: Log catalog load result
	if (!catalogLoaded || catalogCount == 0)
	{
		OutputDebugStringA(("Failed to load catalog from: " + catalogPath + " Count: " + std::to_string(catalogCount)).c_str());
	}
	else
	{
		OutputDebugStringA(("Loaded catalog: " + std::to_string(catalogCount) + " actions").c_str());
	}

	// Don't load user profile automatically - show welcome dialog instead
	// User can choose to load a profile or start with a clean slate

	RefreshActionList();

	// Load background image
	LoadBackgroundTexture("sc_cockpit_1.jpg");
	if (!g_backgroundTexture) LoadBackgroundTexture("background.jpg");

	// Main loop
	bool done = false;
	while (!done)
	{
		// Poll and handle messages
		MSG msg;
		while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
		{
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
			if (msg.message == WM_QUIT)
				done = true;
		}
		if (done)
			break;

		// Handle window resize
		if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
		{
			CleanupRenderTarget();
			g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
			g_ResizeWidth = g_ResizeHeight = 0;
			CreateRenderTarget();
		}

		// Handle window being minimized or screen locked
		if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
		{
			::Sleep(10);
			continue;
		}
		g_SwapChainOccluded = false;

		// Poll DirectInput
		if (g_directInput)
		{
			g_directInput->Poll();
		}

		// Start ImGui frame
		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();

		// Render UI
		RenderUI();

		// Rendering
		ImGui::Render();
		const float clear_color[4] = { 0.01f, 0.02f, 0.04f, 1.00f };
		g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
		g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

		// Present
		HRESULT hr = g_pSwapChain->Present(1, 0);   // Present with vsync
		g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
	}

	// Cleanup
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	CleanupDeviceD3D();
	::DestroyWindow(hwnd);
	::UnregisterClassW(wc.lpszClassName, wc.hInstance);

	return 0;
}

// Helper functions
bool CreateDeviceD3D(HWND hWnd)
{
	DXGI_SWAP_CHAIN_DESC sd;
	ZeroMemory(&sd, sizeof(sd));
	sd.BufferCount = 2;
	sd.BufferDesc.Width = 0;
	sd.BufferDesc.Height = 0;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = 60;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = hWnd;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	UINT createDeviceFlags = 0;
	D3D_FEATURE_LEVEL featureLevel;
	const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
	HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res == DXGI_ERROR_UNSUPPORTED)
		res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res != S_OK)
		return false;

	CreateRenderTarget();
	return true;
}

void CleanupDeviceD3D()
{
	CleanupRenderTarget();
	if (g_backgroundTexture) { g_backgroundTexture->Release(); g_backgroundTexture = nullptr; }
	if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
	if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
	if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
	ID3D11Texture2D* pBackBuffer;
	g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
	g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
	pBackBuffer->Release();
}

void CleanupRenderTarget()
{
	if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
		return true;

	switch (msg)
	{
	case WM_SIZE:
		if (wParam == SIZE_MINIMIZED)
			return 0;
		g_ResizeWidth = (UINT)LOWORD(lParam);
		g_ResizeHeight = (UINT)HIWORD(lParam);
		return 0;
	case WM_SYSCOMMAND:
		if ((wParam & 0xfff0) == SC_KEYMENU)
			return 0;
		break;
	case WM_DESTROY:
		::PostQuitMessage(0);
		return 0;
	}
	return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

void InitializeImGuiStyle()
{
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	// Star Citizen inspired dark blue theme
	colors[ImGuiCol_Text]                   = ImVec4(0.00f, 0.83f, 1.00f, 1.00f); // Cyan
	colors[ImGuiCol_TextDisabled]           = ImVec4(0.00f, 0.50f, 0.60f, 1.00f);
	colors[ImGuiCol_WindowBg]               = ImVec4(0.04f, 0.06f, 0.10f, 0.95f); // Dark blue
	colors[ImGuiCol_ChildBg]                = ImVec4(0.02f, 0.04f, 0.08f, 0.90f);
	colors[ImGuiCol_PopupBg]                = ImVec4(0.05f, 0.08f, 0.12f, 0.98f);
	colors[ImGuiCol_Border]                 = ImVec4(0.00f, 0.60f, 0.80f, 0.50f);
	colors[ImGuiCol_BorderShadow]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	colors[ImGuiCol_FrameBg]                = ImVec4(0.02f, 0.10f, 0.15f, 0.80f);
	colors[ImGuiCol_FrameBgHovered]         = ImVec4(0.00f, 0.40f, 0.60f, 0.40f);
	colors[ImGuiCol_FrameBgActive]          = ImVec4(0.00f, 0.50f, 0.80f, 0.67f);
	colors[ImGuiCol_TitleBg]                = ImVec4(0.02f, 0.08f, 0.12f, 1.00f);
	colors[ImGuiCol_TitleBgActive]          = ImVec4(0.00f, 0.30f, 0.50f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed]       = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);
	colors[ImGuiCol_MenuBarBg]              = ImVec4(0.02f, 0.08f, 0.12f, 1.00f);
	colors[ImGuiCol_ScrollbarBg]            = ImVec4(0.02f, 0.05f, 0.08f, 0.53f);
	colors[ImGuiCol_ScrollbarGrab]          = ImVec4(0.00f, 0.40f, 0.60f, 1.00f);
	colors[ImGuiCol_ScrollbarGrabHovered]   = ImVec4(0.00f, 0.50f, 0.80f, 1.00f);
	colors[ImGuiCol_ScrollbarGrabActive]    = ImVec4(0.00f, 0.60f, 1.00f, 1.00f);
	colors[ImGuiCol_CheckMark]              = ImVec4(0.00f, 1.00f, 0.53f, 1.00f); // Green
	colors[ImGuiCol_SliderGrab]             = ImVec4(0.00f, 0.60f, 0.90f, 1.00f);
	colors[ImGuiCol_SliderGrabActive]       = ImVec4(0.00f, 0.80f, 1.00f, 1.00f);
	colors[ImGuiCol_Button]                 = ImVec4(0.00f, 0.40f, 0.60f, 0.60f);
	colors[ImGuiCol_ButtonHovered]          = ImVec4(0.00f, 0.50f, 0.80f, 1.00f);
	colors[ImGuiCol_ButtonActive]           = ImVec4(0.00f, 0.60f, 1.00f, 1.00f);
	colors[ImGuiCol_Header]                 = ImVec4(0.00f, 0.40f, 0.60f, 0.60f);
	colors[ImGuiCol_HeaderHovered]          = ImVec4(0.00f, 0.50f, 0.80f, 0.80f);
	colors[ImGuiCol_HeaderActive]           = ImVec4(0.00f, 0.60f, 1.00f, 1.00f);
	colors[ImGuiCol_Separator]              = ImVec4(0.00f, 0.50f, 0.70f, 0.50f);
	colors[ImGuiCol_SeparatorHovered]       = ImVec4(0.00f, 0.60f, 0.90f, 0.78f);
	colors[ImGuiCol_SeparatorActive]        = ImVec4(0.00f, 0.70f, 1.00f, 1.00f);
	colors[ImGuiCol_ResizeGrip]             = ImVec4(0.00f, 0.40f, 0.60f, 0.25f);
	colors[ImGuiCol_ResizeGripHovered]      = ImVec4(0.00f, 0.50f, 0.80f, 0.67f);
	colors[ImGuiCol_ResizeGripActive]       = ImVec4(0.00f, 0.60f, 1.00f, 0.95f);
	colors[ImGuiCol_Tab]                    = ImVec4(0.00f, 0.30f, 0.50f, 0.86f);
	colors[ImGuiCol_TabHovered]             = ImVec4(0.00f, 0.50f, 0.80f, 0.80f);
	colors[ImGuiCol_TabActive]              = ImVec4(0.00f, 0.40f, 0.70f, 1.00f);
	colors[ImGuiCol_TabUnfocused]           = ImVec4(0.02f, 0.08f, 0.12f, 0.97f);
	colors[ImGuiCol_TabUnfocusedActive]     = ImVec4(0.00f, 0.25f, 0.40f, 1.00f);
	// colors[ImGuiCol_DockingPreview]         = ImVec4(0.00f, 0.60f, 1.00f, 0.70f); // Requires docking branch
	colors[ImGuiCol_TableHeaderBg]          = ImVec4(0.02f, 0.10f, 0.15f, 1.00f);
	colors[ImGuiCol_TableBorderStrong]      = ImVec4(0.00f, 0.50f, 0.70f, 1.00f);
	colors[ImGuiCol_TableBorderLight]       = ImVec4(0.00f, 0.30f, 0.50f, 1.00f);
	colors[ImGuiCol_TableRowBg]             = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	colors[ImGuiCol_TableRowBgAlt]          = ImVec4(1.00f, 1.00f, 1.00f, 0.06f);

	// Rounding
	style.WindowRounding = 6.0f;
	style.FrameRounding = 4.0f;
	style.ScrollbarRounding = 9.0f;
	style.GrabRounding = 3.0f;
	style.TabRounding = 4.0f;

	// Spacing
	style.WindowPadding = ImVec2(10, 10);
	style.FramePadding = ImVec2(8, 4);
	style.ItemSpacing = ImVec2(10, 5);
}

void LoadBackgroundTexture(const char* filename)
{
	// TODO: Implement texture loading from file
	// This requires DirectXTex or STB image library
	// For now, we'll use solid color background
}

// Convert input ID to friendly display name with device info
std::string InputIdToFriendlyName(const std::string& inputId)
{
	// Parse device index from inputId (e.g., "js3_button24" -> device 3)
	std::regex devicePattern("^(js|gp)(\\d+)_(.+)$");
	std::smatch match;

	if (std::regex_match(inputId, match, devicePattern))
	{
		std::string deviceType = match[1].str(); // "js" or "gp"
		int deviceIndex = std::stoi(match[2].str()) - 1; // Convert to 0-based
		std::string inputPart = match[3].str(); // "button24", "x", etc.

		// Get device name from registry
		std::string deviceName = "Unknown Device";
		if (deviceIndex >= 0 && deviceIndex < static_cast<int>(g_deviceNames.size()))
		{
			deviceName = g_deviceNames[deviceIndex];
		}

		// Parse button number
		std::regex buttonPattern("button(\\d+)");
		std::smatch buttonMatch;
		if (std::regex_match(inputPart, buttonMatch, buttonPattern))
		{
			std::string buttonNum = buttonMatch[1].str();
			return deviceName + " Button " + buttonNum;
		}

		// Parse POV/Hat switch
		std::regex povPattern("pov(\\d+)_(up|down|left|right)");
		std::smatch povMatch;
		if (std::regex_match(inputPart, povMatch, povPattern))
		{
			std::string hatNum = povMatch[1].str();
			std::string direction = povMatch[2].str();
			// Capitalize direction
			direction[0] = std::toupper(direction[0]);
			return deviceName + " Hat " + hatNum + " " + direction;
		}

		// Handle axes
		if (inputPart == "x") return deviceName + " X-Axis";
		if (inputPart == "y") return deviceName + " Y-Axis";
		if (inputPart == "z") return deviceName + " Z-Axis (Throttle/Twist)";
		if (inputPart == "rotx") return deviceName + " X-Rotation";
		if (inputPart == "roty") return deviceName + " Y-Rotation";
		if (inputPart == "rotz") return deviceName + " Z-Rotation (Rudder)";

		// Handle sliders
		std::regex sliderPattern("slider(\\d+)");
		std::smatch sliderMatch;
		if (std::regex_match(inputPart, sliderMatch, sliderPattern))
		{
			std::string sliderNum = sliderMatch[1].str();
			return deviceName + " Slider " + sliderNum;
		}

		// Generic fallback
		return deviceName + " " + inputPart;
	}

	// Keyboard/mouse - use existing humanize logic
	return sc_keybinds::KeybindProfile::ToDisplayName(inputId);
}

bool LoadMasterCatalog(const std::string& catalogPath)
{
	g_masterCatalog.clear();

	std::ifstream file(catalogPath);
	if (!file.is_open())
	{
		return false;
	}

	std::string line;
	std::string content;
	while (std::getline(file, line))
	{
		content += line + "\n";
	}
	file.close();

	// Parse correlated catalog XML format
	// Format: <bind stable_id="..." normalized_token="..." context_id="..." context="..." category_id="..." category="..." action_name="..." description="..." mode="..." actionmap="..." />
	// All catalogs now have actionmap attribute

	try
	{
		std::regex bindPattern(
			"<bind\\s+"
			"stable_id=\"([^\"]+)\"\\s+"
			"normalized_token=\"([^\"]+)\"\\s+"
			"context_id=\"([^\"]+)\"\\s+"
			"context=\"([^\"]+)\"\\s+"
			"category_id=\"([^\"]+)\"\\s+"
			"category=\"([^\"]+)\"\\s+"
			"action_name=\"([^\"]+)\"\\s+"
			"description=\"([^\"]+)\"\\s+"
			"mode=\"([^\"]+)\"\\s+"
			"actionmap=\"([^\"]+)\"\\s*/>"
		);

		std::smatch match;
		std::string::const_iterator searchStart(content.cbegin());

		int count = 0;
		int attempts = 0;
		while (std::regex_search(searchStart, content.cend(), match, bindPattern))
		{
			attempts++;
			MasterCatalogEntry entry;
			entry.stableId = match[1].str();
			entry.normalizedToken = match[2].str();
			entry.contextId = match[3].str();
			entry.context = match[4].str();
			entry.categoryId = match[5].str();
			entry.category = match[6].str();
			entry.actionName = match[7].str();
			entry.description = match[8].str();
			entry.mode = match[9].str();
			entry.actionMap = match[10].str();

			g_masterCatalog.push_back(entry);
			count++;

			searchStart = match.suffix().first;
		}

		// Debug: Show parse results
		if (count == 0 && content.length() > 0)
		{
			// Try to find at least one <bind tag to see if the file has content
			size_t bindPos = content.find("<bind");
			std::string debugMsg = "Regex failed. Content length: " + std::to_string(content.length()) + 
								   "\nFirst <bind at: " + std::to_string(bindPos);
			if (bindPos != std::string::npos && bindPos + 200 < content.length())
			{
				debugMsg += "\nSample: " + content.substr(bindPos, 200);
			}
			OutputDebugStringA(debugMsg.c_str());
		}

		return count > 0;
	}
	catch (const std::regex_error& e)
	{
		OutputDebugStringA(("Regex error in LoadMasterCatalog: " + std::string(e.what())).c_str());
		return false;
	}
	catch (const std::exception& e)
	{
		OutputDebugStringA(("Exception in LoadMasterCatalog: " + std::string(e.what())).c_str());
		return false;
	}
}

// Map catalog context_id to Star Citizen actionmap names
std::string MapContextToActionMap(const std::string& contextId)
{
	// Create a mapping from friendly catalog context to actual SC actionmap names
	static const std::map<std::string, std::string> contextToActionMap = {
		{"on_foot", "player"},
		{"ship", "spaceship_movement"},
		{"ground_vehicle", "vehicle_driver"},
		{"camera", "spaceship_view"},
		{"eva", "zero_g"},
		{"turret", "turret"},
		{"vehicle", "vehicle_driver"}
	};

	// Convert to lowercase for case-insensitive lookup
	std::string lowerContext = contextId;
	std::transform(lowerContext.begin(), lowerContext.end(), lowerContext.begin(), ::tolower);

	auto it = contextToActionMap.find(lowerContext);
	if (it != contextToActionMap.end())
	{
		return it->second;
	}

	// Fallback: use the contextId as-is
	return contextId;
}

// Check if actionMap matches the expected context (with fuzzy matching for variations)
bool ActionMapMatches(const std::string& actionMap, const std::string& expectedActionMap)
{
	if (actionMap == expectedActionMap)
		return true;

	// Handle spaceship variations (spaceship_movement, spaceship_general, spaceship_targeting, etc.)
	if (expectedActionMap == "spaceship_movement" && actionMap.find("spaceship_") == 0)
		return true;

	// Handle player variations (player, player_choice, player_emotes)
	if (expectedActionMap == "player" && actionMap.find("player") == 0)
		return true;

	// Handle vehicle variations
	if (expectedActionMap == "vehicle_driver" && actionMap.find("vehicle_") == 0)
		return true;

	return false;
}

void RefreshActionList()
{
	g_filteredActions.clear();

	// Start with all actions from the user's profile
	g_filteredActions = g_profile.GetActions();

	// TODO: Add unbound entries from master catalog if needed

	std::string searchStr = g_searchBuffer;

	if (!searchStr.empty())
	{
		// Filter by search text
		auto it = std::remove_if(g_filteredActions.begin(), g_filteredActions.end(),
			[&searchStr](const sc_keybinds::ActionBinding& action) {
				std::string nameLower = action.actionName;
				std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);
				std::string searchLower = searchStr;
				std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);
				return nameLower.find(searchLower) == std::string::npos;
			});
		g_filteredActions.erase(it, g_filteredActions.end());
	}

	// Sort by actionMap, then actionName
	std::sort(g_filteredActions.begin(), g_filteredActions.end(),
		[](const sc_keybinds::ActionBinding& a, const sc_keybinds::ActionBinding& b) {
			if (a.actionMap != b.actionMap) return a.actionMap < b.actionMap;
			return a.actionName < b.actionName;
		});
}

void OnCapturedInput(const DirectInputCapture::InputEvent& evt)
{
	// Handle capture mode (adding new binding)
	if (g_isCapturing)
	{
		g_capturedInputId = evt.inputId;
		std::string displayName = sc_keybinds::KeybindProfile::ToDisplayName(g_capturedInputId);
		snprintf(g_capturedInput, sizeof(g_capturedInput), "%s", displayName.c_str());
		g_isCapturing = false;
		return;
	}

	// Handle listen mode (find what this key is bound to)
	if (g_isListening)
	{
		g_isListening = false;

		// Search for all actions that have this input bound
		std::vector<sc_keybinds::ActionBinding*> foundActions;

		for (auto& action : g_filteredActions)
		{
			for (const auto& binding : action.bindings)
			{
				if (binding.inputId == evt.inputId)
				{
					foundActions.push_back(&action);
					break;
				}
			}
		}

		if (foundActions.empty())
		{
			// Input not bound to anything
			g_selectedAction = nullptr;
			g_highlightedAction = nullptr;
		}
		else if (foundActions.size() == 1)
		{
			// Single binding - select, highlight, and animate
			g_selectedAction = foundActions[0];
			g_highlightedAction = foundActions[0];
			g_highlightStartTime = (float)ImGui::GetTime();

			// Find the catalog entry for this action to navigate to correct context/category
			MasterCatalogEntry* foundEntry = nullptr;
			for (auto& entry : g_masterCatalog)
			{
				if (entry.actionName == foundActions[0]->actionName && 
					entry.actionMap == foundActions[0]->actionMap)
				{
					foundEntry = &entry;
					break;
				}
			}

			// Navigate to the action's context and category
			if (foundEntry)
			{
				// This will be used by the UI to navigate to the correct context
				// Store the target context/category for the UI to pick up
				extern std::string g_navigationContext;
				extern std::string g_navigationCategory;
				g_navigationContext = foundEntry->context;
				g_navigationCategory = foundEntry->category;
				g_needsUIRefresh = true;
			}
		}
		else
		{
			// Multiple bindings - show conflict dialog
			g_conflictedActions = foundActions;
			g_conflictInputId = evt.inputId;
			g_showConflictDialog = true;
		}
	}
}

void RenderUI()
{
	// Conflict resolution dialog
	if (g_showConflictDialog)
	{
		ImGui::OpenPopup("Binding Conflict");
	}

	// Conflict dialog modal
	ImVec2 dialogSize = ImVec2(600.0f, 0.0f); // Set minimum width
	ImGui::SetNextWindowSize(dialogSize, ImGuiCond_Appearing);
	if (ImGui::BeginPopupModal("Binding Conflict", &g_showConflictDialog, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.65f, 0.0f, 1.0f));
		ImGui::TextWrapped("Multiple actions are bound to the same input:");
		ImGui::PopStyleColor();

		ImGui::Spacing();

		std::string displayName = sc_keybinds::KeybindProfile::ToDisplayName(g_conflictInputId);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.53f, 1.0f));
		ImGui::TextWrapped("%s", displayName.c_str());
		ImGui::PopStyleColor();

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		ImGui::Text("Conflicting actions:");
		ImGui::Spacing();

		for (size_t i = 0; i < g_conflictedActions.size(); ++i)
		{
			auto* action = g_conflictedActions[i];
			ImGui::PushID((int)i);

			// Create a two-column layout for better spacing
			ImGui::Columns(2, nullptr, false);
			ImGui::SetColumnWidth(0, 480.0f); // Width for action text

			ImGui::BulletText("%s - %s", action->actionMap.c_str(), action->actionName.c_str());

			ImGui::NextColumn();

			if (ImGui::Button("Unbind", ImVec2(90, 0)))
			{
				// Find and remove the binding with this inputId
				for (size_t bindIdx = 0; bindIdx < action->bindings.size(); ++bindIdx)
				{
					if (action->bindings[bindIdx].inputId == g_conflictInputId)
					{
						g_profile.RemoveBinding(action->actionMap, action->actionName, bindIdx);

						// Refresh the action from profile
						auto allActions = g_profile.GetActions();
						for (auto& a : allActions)
						{
							if (a.actionMap == action->actionMap && a.actionName == action->actionName)
							{
								*action = a;
								break;
							}
						}
						break;
					}
				}
			}

			ImGui::Columns(1); // Reset columns

			ImGui::PopID();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (ImGui::Button("Keep All", ImVec2(120, 0)))
		{
			g_showConflictDialog = false;
			g_conflictedActions.clear();
			g_conflictInputId.clear();
		}

		ImGui::SameLine();

		if (ImGui::Button("Close", ImVec2(120, 0)))
		{
			g_showConflictDialog = false;
			g_conflictedActions.clear();
			g_conflictInputId.clear();
		}

		ImGui::EndPopup();
	}

	// Main window (fullscreen)
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);

	ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | 
									ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
									ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar;

	ImGui::Begin("SC Keybinds", nullptr, window_flags);

	// Increment frame counter
	g_frameCount++;

	// Welcome dialog (shown on first launch) - must be after ImGui::Begin
	// Wait a frame to ensure everything is initialized, and only open once
	if (g_showWelcomeDialog && g_frameCount > 1 && !g_welcomePopupOpened)
	{
		ImGui::OpenPopup("Welcome");
		g_welcomePopupOpened = true;
	}

	if (ImGui::BeginPopupModal("Welcome", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::TextWrapped("Welcome to SC Keybind Manager!");
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		ImGui::TextWrapped(
			"This application helps you manage your Star Citizen keybindings.\n\n"
			"You can start with a clean slate and build your profile from scratch,\n"
			"or load an existing Star Citizen keybind XML file.\n\n"
			"What would you like to do?"
		);

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		float buttonWidth = 200.0f;
		float spacing = 20.0f;
		float totalWidth = (buttonWidth * 2) + spacing;
		float startX = (ImGui::GetContentRegionAvail().x - totalWidth) * 0.5f;

		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);

		if (ImGui::Button("Load XML Profile", ImVec2(buttonWidth, 40)))
		{
			// Open file dialog to load an XML
			OPENFILENAMEA ofn = {};
			char szFile[260] = {};

			ofn.lStructSize = sizeof(ofn);
			ofn.hwndOwner = NULL;
			ofn.lpstrFile = szFile;
			ofn.nMaxFile = sizeof(szFile);
			ofn.lpstrFilter = "XML Files\0*.xml\0All Files\0*.*\0";
			ofn.nFilterIndex = 1;
			ofn.lpstrFileTitle = NULL;
			ofn.nMaxFileTitle = 0;
			ofn.lpstrInitialDir = NULL;
			ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

			if (GetOpenFileNameA(&ofn))
			{
				// Load the selected XML file
				g_profile.Clear();
				g_selectedAction = nullptr;
				g_selectedCatalogEntry = nullptr;
				g_highlightedAction = nullptr;

				std::string errorMsg;
				if (g_profile.LoadFromXmlFile(szFile, &errorMsg))
				{
					RefreshActionList();
					int loadedActions = (int)g_profile.GetActions().size();
					g_statusMessage = "Profile loaded: " + std::to_string(loadedActions) + " actions";
					g_statusMessageTime = (float)ImGui::GetTime();
					g_profileLoaded = true;
					g_needsUIRefresh = true;  // Trigger UI rebuild
				}
				else
				{
					g_statusMessage = "Error loading profile: " + errorMsg;
					g_statusMessageTime = (float)ImGui::GetTime();
				}
			}

			g_showWelcomeDialog = false;
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine(0, spacing);

		if (ImGui::Button("Start Clean", ImVec2(buttonWidth, 40)))
		{
			// Start with empty profile
			g_profile.Clear();
			RefreshActionList();
			g_statusMessage = "Starting with clean profile";
			g_statusMessageTime = (float)ImGui::GetTime();
			g_profileLoaded = true;
			g_needsUIRefresh = true;  // Trigger UI rebuild
			g_showWelcomeDialog = false;
			ImGui::CloseCurrentPopup();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		ImGui::TextWrapped("Tip: You can always load a profile later from File > Load Profile...");

		ImGui::EndPopup();
	}

	// Menu bar
	if (ImGui::BeginMenuBar())
	{
		// Debug: Show welcome dialog state
		if (g_showWelcomeDialog)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 0.0f, 1.0f));
			ImGui::Text("[Welcome Dialog Active]");
			ImGui::PopStyleColor();
		}

		if (ImGui::BeginMenu("File"))
		{
			if (ImGui::MenuItem("Load Profile...", "Ctrl+O"))
			{
				// Open file dialog to load an XML
				OPENFILENAMEA ofn = {};
				char szFile[260] = {};

				ofn.lStructSize = sizeof(ofn);
				ofn.hwndOwner = NULL;
				ofn.lpstrFile = szFile;
				ofn.nMaxFile = sizeof(szFile);
				ofn.lpstrFilter = "XML Files\0*.xml\0All Files\0*.*\0";
				ofn.nFilterIndex = 1;
				ofn.lpstrFileTitle = NULL;
				ofn.nMaxFileTitle = 0;
				ofn.lpstrInitialDir = NULL;
				ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

				if (GetOpenFileNameA(&ofn))
				{
					g_profile.Clear();
					g_selectedAction = nullptr;
					g_selectedCatalogEntry = nullptr;
					g_highlightedAction = nullptr;

					std::string errorMsg;
					if (g_profile.LoadFromXmlFile(szFile, &errorMsg))
					{
						RefreshActionList();
						int loadedActions = (int)g_profile.GetActions().size();
						g_statusMessage = "Profile loaded: " + std::to_string(loadedActions) + " actions";
						g_statusMessageTime = (float)ImGui::GetTime();
						g_profileLoaded = true;
						g_needsUIRefresh = true;  // Trigger UI rebuild
					}
					else
					{
						g_statusMessage = "Error loading profile: " + errorMsg;
						g_statusMessageTime = (float)ImGui::GetTime();
					}
				}
			}
			if (ImGui::MenuItem("Save Profile", "Ctrl+S"))
			{
				std::string outPath = g_settings.mappingsFolder + "\\custom_profile.xml";
				g_profile.SaveToXmlFile(outPath);
				sc_keybinds::SaveLocalSettings("SC_Keybinds.settings.ini", g_settings);
			}
			if (ImGui::MenuItem("Reload All"))
			{
				// Reload everything: catalog + user bindings
				g_profile.Clear();

				// Reload local catalog
				std::string errorMsg;
				g_profile.LoadMasterCatalogFromXml("defaultProfile.xml", &errorMsg);

				// Reload user bindings
				if (!g_settings.mappingsFolder.empty())
				{
					g_profile.LoadFromMappingsFolder(g_settings.mappingsFolder);
				}

				RefreshActionList();
				g_needsUIRefresh = true;  // Trigger UI rebuild
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Exit", "Alt+F4"))
			{
				::PostQuitMessage(0);
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("View"))
		{
			ImGui::MenuItem("Show Categories", nullptr, nullptr, false);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("About"))
		{
			if (ImGui::MenuItem("App"))
			{
				// Show app information
				char msgBuf[1024];
				snprintf(msgBuf, sizeof(msgBuf), 
					"SC Keybind Manager\n"
					"Version 1.0.0\n\n"
					"A modern, user-friendly interface for managing Star Citizen keybindings.\n\n"
					"Features:\n"
					"- Visual keybind editor with real-time capture\n"
					"- Master catalog of all available actions\n"
					"- Conflict detection and resolution\n"
					"- Support for keyboard, mouse, and joystick inputs\n"
					"- Search and filter capabilities\n"
					"- Import and export Star Citizen profiles\n\n"
					"Project by the Star Citizen community");
				MessageBoxA(NULL, msgBuf, "About SC Keybind Manager", MB_OK | MB_ICONINFORMATION);
			}

			if (ImGui::MenuItem("Debug"))
			{
				// Show debug/diagnostic info
				std::string sampleActions;
				int sampleCount = 0;

				// Group actions by actionMap
				std::map<std::string, std::vector<std::string>> actionsByMap;
				for (const auto& action : g_profile.GetActions())
				{
					if (!action.bindings.empty())
					{
						actionsByMap[action.actionMap].push_back(action.actionName);
					}
				}

				for (const auto& [mapName, actions] : actionsByMap)
				{
					if (sampleCount < 30)
					{
						sampleActions += "\n[" + mapName + "]\n";
						for (size_t i = 0; i < actions.size() && i < 5; ++i)
						{
							sampleActions += "  " + actions[i] + "\n";
							sampleCount++;
						}
					}
				}

				int catalogCount = (int)g_masterCatalog.size();
				int totalActions = (int)g_profile.GetActions().size();
				int boundCount = 0;
				for (const auto& action : g_profile.GetActions())
				{
					if (!action.bindings.empty()) boundCount++;
				}

				char msgBuf[2048];
				snprintf(msgBuf, sizeof(msgBuf), 
					"Debug Information\n\n"
					"Master Catalog: %d actions\n"
					"Loaded Profile: %d actions\n"
					"Bound: %d\n\n"
					"Sample loaded actions (grouped by actionMap):\n%s",
					catalogCount, totalActions, boundCount, sampleActions.c_str());
				MessageBoxA(NULL, msgBuf, "Debug Info", MB_OK | MB_ICONINFORMATION);
			}
			ImGui::EndMenu();
		}
		ImGui::EndMenuBar();
	}

	// Search bar with Listen button
	float listenButtonWidth = 120.0f;
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - listenButtonWidth - 10.0f);
	static bool searchChanged = false;
	if (ImGui::InputTextWithHint("##search", "Search actions (try: gear, weapons, flight, etc.)", 
								  g_searchBuffer, sizeof(g_searchBuffer)))
	{
		RefreshActionList();
		searchChanged = true; // Force category list rebuild
	}

	ImGui::SameLine();

	// Listen button
	if (g_isListening)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.8f, 0.4f, 0.7f)); // Green glow
		if (ImGui::Button("[Listening...]", ImVec2(listenButtonWidth, 0)))
		{
			g_isListening = false;
		}
		ImGui::PopStyleColor();

		// Show tooltip
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Press any key/button to find what it's bound to\nClick to cancel");
		}
	}
	else
	{
		if (ImGui::Button("Listen", ImVec2(listenButtonWidth, 0)))
		{
			g_isListening = true;
			g_isCapturing = false; // Can't capture and listen at same time
		}

		// Show tooltip
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Press any key/button/axis to find what action it's bound to");
		}
	}

	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();

	// Main content area (3 columns: context selector, actions list, bindings)
	ImGui::BeginChild("Content", ImVec2(0, -60), false);

	ImGui::Columns(3, "main_columns", true);
	static bool init_columns = false;
	if (!init_columns)
	{
		ImGui::SetColumnWidth(0, ImGui::GetWindowWidth() * 0.12f);  // Left: Context selector (reduced)
		ImGui::SetColumnWidth(1, ImGui::GetWindowWidth() * 0.48f);  // Middle: Actions list (reduced)
		ImGui::SetColumnWidth(2, ImGui::GetWindowWidth() * 0.40f);  // Right: Bindings (increased)
		init_columns = true;
	}

	// === LEFT COLUMN: Context Selector ===
	ImGui::Text("Context");
	ImGui::Separator();

	// Build context list from master catalog
	static std::vector<std::string> contexts;
	static std::map<std::string, std::map<std::string, std::vector<MasterCatalogEntry*>>> contextCategoryMap;
	static std::string selectedContext = "";
	static std::string selectedCategory = ""; // Track selected category for navigation
	static bool contextsBuilt = false;

	// Rebuild contexts if needed (e.g., when profile is loaded/changed)
	if (g_needsUIRefresh)
	{
		contextsBuilt = false;
		g_needsUIRefresh = false;
	}

	// Handle navigation request from Listen mode
	if (!g_navigationContext.empty())
	{
		selectedContext = g_navigationContext;
		selectedCategory = g_navigationCategory;
		g_navigationContext.clear();
		g_navigationCategory.clear();
		contextsBuilt = false; // Rebuild to ensure data is current
	}

	if (!contextsBuilt)
	{
		contexts.clear();
		contextCategoryMap.clear();

		// Group by Context -> Category -> Entries
		for (auto& entry : g_masterCatalog)
		{
			contextCategoryMap[entry.context][entry.category].push_back(&entry);
		}

		// Extract unique contexts
		for (const auto& [context, categories] : contextCategoryMap)
		{
			contexts.push_back(context);
		}

		// Sort contexts
		std::sort(contexts.begin(), contexts.end());

		// Select first context if none selected (don't auto-select __ALL_LOADED__)
		if (!contexts.empty() && selectedContext.empty())
		{
			selectedContext = contexts[0];
		}

		contextsBuilt = true;
	}

	// Display context list as selectable items
	ImGui::BeginChild("ContextList", ImVec2(0, 0), true);

	for (const auto& context : contexts)
	{
		bool isSelected = (context == selectedContext);
		if (ImGui::Selectable(context.c_str(), isSelected))
		{
			selectedContext = context;
		}
	}

	ImGui::EndChild();

	ImGui::NextColumn();

	// === MIDDLE COLUMN: Category Tabs and Actions List ===
	ImGui::Text("Actions");
	ImGui::Separator();

	// Check if search is active
	bool hasSearchTerm = strlen(g_searchBuffer) > 0;

	if (hasSearchTerm)
	{
		// SEARCH MODE: Show all matching actions across all contexts in a single list
		std::string searchLower = g_searchBuffer;
		std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);

		// Collect all matching entries
		std::vector<MasterCatalogEntry*> searchResults;
		for (const auto& [context, categories] : contextCategoryMap)
		{
			for (const auto& [categoryName, entries] : categories)
			{
				for (auto* entry : entries)
				{
					std::string descLower = entry->description;
					std::transform(descLower.begin(), descLower.end(), descLower.begin(), ::tolower);
					if (descLower.find(searchLower) != std::string::npos)
					{
						searchResults.push_back(entry);
					}
				}
			}
		}

		// Display search results in a single tab
		if (ImGui::BeginTabBar("SearchTabBar", ImGuiTabBarFlags_None))
		{
			std::string tabLabel = "Search Results (" + std::to_string(searchResults.size()) + ")";
			if (ImGui::BeginTabItem(tabLabel.c_str()))
			{
				ImGui::BeginChild("SearchResultsList", ImVec2(0, 0), true);

				for (auto* entry : searchResults)
				{
					// Check if this entry is bound in the user's profile
					const sc_keybinds::ActionBinding* boundAction = nullptr;
					for (const auto& action : g_profile.GetActions())
					{
						// Match by exact action name - the catalog now has the correct SC action names
						if (action.actionName == entry->actionName)
						{
							boundAction = &action;
							break;
						}
					}

					// Check if this action is selected or highlighted
					bool isSelected = (g_selectedAction && boundAction && 
									   g_selectedAction->actionMap == boundAction->actionMap &&
									   g_selectedAction->actionName == boundAction->actionName);
					bool isHighlighted = (g_highlightedAction && boundAction && 
										  g_highlightedAction->actionMap == boundAction->actionMap &&
										  g_highlightedAction->actionName == boundAction->actionName);

					// Calculate highlight color
					ImVec4 highlightColor = ImVec4(0.0f, 1.0f, 0.53f, 1.0f);
					float alpha = 0.0f;

					if (isHighlighted)
					{
						float elapsed = (float)ImGui::GetTime() - g_highlightStartTime;
						if (elapsed < g_highlightDuration)
						{
							alpha = 1.0f - (elapsed / g_highlightDuration);
						}
						else
						{
							g_highlightedAction = nullptr;
							isHighlighted = false;
						}
					}

					// Build display text with context prefix
					std::string displayText = entry->context + " > " + entry->category + " > " + entry->description;
					std::string bindingBadge;
					ImVec4 badgeColor;

					if (boundAction && !boundAction->bindings.empty())
					{
						bindingBadge = "[" + std::to_string(boundAction->bindings.size()) + "]";
						badgeColor = ImVec4(0.0f, 1.0f, 0.53f, 1.0f);
					}
					else
					{
						bindingBadge = "[-]";
						badgeColor = ImVec4(1.0f, 0.4f, 0.0f, 1.0f);
					}

					// Apply highlight
					if (isHighlighted && alpha > 0.0f)
					{
						ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.6f));
						ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.7f));
						ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.8f));
					}

					ImGui::PushID(entry);
					if (ImGui::Selectable(displayText.c_str(), isSelected))
					{
						if (boundAction)
						{
							g_selectedCatalogEntry = nullptr;
							for (auto& action : g_filteredActions)
							{
								if (action.actionMap == boundAction->actionMap &&
									action.actionName == boundAction->actionName)
								{
									g_selectedAction = &action;
									break;
								}
							}
						}
						else
						{
							g_selectedAction = nullptr;
							g_selectedCatalogEntry = entry;
						}
					}
					ImGui::PopID();

					if (isHighlighted && alpha > 0.0f)
					{
						ImGui::PopStyleColor(3);
					}

					// Right-justify the badge
					float windowWidth = ImGui::GetWindowWidth();
					float badgeWidth = ImGui::CalcTextSize(bindingBadge.c_str()).x;
					ImGui::SameLine(windowWidth - badgeWidth - 25);
					ImGui::PushStyleColor(ImGuiCol_Text, badgeColor);
					ImGui::Text("%s", bindingBadge.c_str());
					ImGui::PopStyleColor();
				}

				ImGui::EndChild();
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
	}
	else
	{
		// Show context-based tabs
		// Get categories for the selected context
		if (!selectedContext.empty() && contextCategoryMap.count(selectedContext) > 0)
		{
			auto& categories = contextCategoryMap[selectedContext];

			// Display as tabs
			if (ImGui::BeginTabBar("CategoryTabs", ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_FittingPolicyScroll))
			{
				for (auto& [categoryName, entries] : categories)
				{
					int matchCount = (int)entries.size();

					// Tab with count
					std::string tabLabel = categoryName + " (" + std::to_string(matchCount) + ")";

					// Auto-select tab if this is the navigation target category
					ImGuiTabItemFlags tabFlags = ImGuiTabItemFlags_None;
					if (!selectedCategory.empty() && categoryName == selectedCategory)
					{
						tabFlags = ImGuiTabItemFlags_SetSelected;
						selectedCategory.clear(); // Clear after setting once
					}

					if (ImGui::BeginTabItem(tabLabel.c_str(), nullptr, tabFlags))
					{
						// Scrollable list of functions in this category
						ImGui::BeginChild("ActionsList", ImVec2(0, 0), true);

						// DEBUG: Show how many actions we're checking against
						int profileActionCount = (int)g_profile.GetActions().size();
						ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 0.7f));
						ImGui::Text("Checking %d catalog entries against %d loaded actions", 
							(int)entries.size(), profileActionCount);
						ImGui::PopStyleColor();
						ImGui::Separator();

						// DEBUG: Show first few profile action names for comparison
						static bool shownDebug = false;
						if (!shownDebug && profileActionCount > 0)
						{
							ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.7f, 0.7f, 0.0f, 1.0f));
							ImGui::Text("Sample profile actions:");
							int count = 0;
							for (const auto& action : g_profile.GetActions())
							{
								if (count++ < 5)
								{
									ImGui::Text("  '%s' (map: %s)", action.actionName.c_str(), action.actionMap.c_str());
								}
							}
							ImGui::Text("Sample catalog actions from this tab:");
							count = 0;
							for (auto* entry : entries)
							{
								if (count++ < 5)
								{
									ImGui::Text("  '%s' (map: %s)", entry->actionName.c_str(), entry->context.c_str());
								}
							}
							ImGui::PopStyleColor();
							ImGui::Separator();
							shownDebug = true;
						}

						for (auto* entry : entries)
						{
							// Check if this entry is bound in the user's profile
							const sc_keybinds::ActionBinding* boundAction = nullptr;
							for (const auto& action : g_profile.GetActions())
							{
								// Match by exact action name - the catalog now has the correct SC action names
								if (action.actionName == entry->actionName)
								{
									boundAction = &action;
									break;
								}
							}

							// Check if this action is selected or highlighted
							bool isSelected = (g_selectedAction && boundAction && 
											   g_selectedAction->actionMap == boundAction->actionMap &&
											   g_selectedAction->actionName == boundAction->actionName);
							bool isHighlighted = (g_highlightedAction && boundAction && 
												  g_highlightedAction->actionMap == boundAction->actionMap &&
												  g_highlightedAction->actionName == boundAction->actionName);

							// Calculate highlight color based on time
							ImVec4 highlightColor = ImVec4(0.0f, 1.0f, 0.53f, 1.0f); // Green
							float alpha = 0.0f;

							if (isHighlighted)
							{
								float elapsed = (float)ImGui::GetTime() - g_highlightStartTime;
								if (elapsed < g_highlightDuration)
								{
									// Fade out animation
									alpha = 1.0f - (elapsed / g_highlightDuration);
								}
								else
								{
									// Animation complete
									g_highlightedAction = nullptr;
									isHighlighted = false;
								}
							}

							// Build display text with binding count (right-justified)
							std::string displayText = entry->description;
							std::string bindingBadge;
							ImVec4 badgeColor;

							if (boundAction && !boundAction->bindings.empty())
							{
								bindingBadge = "[" + std::to_string(boundAction->bindings.size()) + "]";
								badgeColor = ImVec4(0.0f, 1.0f, 0.53f, 1.0f); // Green
							}
							else
							{
								bindingBadge = "[-]";
								badgeColor = ImVec4(1.0f, 0.4f, 0.0f, 1.0f); // Orange
							}

							// Apply highlight background color
							if (isHighlighted && alpha > 0.0f)
							{
								ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.6f));
								ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.7f));
								ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(highlightColor.x, highlightColor.y, highlightColor.z, alpha * 0.8f));
							}

							ImGui::PushID(entry);
							if (ImGui::Selectable(displayText.c_str(), isSelected))
							{
								if (boundAction)
								{
									// Find the mutable version in g_filteredActions
									g_selectedCatalogEntry = nullptr;
									for (auto& action : g_filteredActions)
									{
										if (action.actionMap == boundAction->actionMap &&
											action.actionName == boundAction->actionName)
										{
											g_selectedAction = &action;
											break;
										}
									}
								}
								else
								{
									// Unbound action - store catalog entry for binding
									g_selectedAction = nullptr;
									g_selectedCatalogEntry = entry;
								}
							}
							ImGui::PopID();

							if (isHighlighted && alpha > 0.0f)
							{
								ImGui::PopStyleColor(3);
							}

							// Right-justify the binding badge
							float windowWidth = ImGui::GetWindowWidth();
							float badgeWidth = ImGui::CalcTextSize(bindingBadge.c_str()).x;
							ImGui::SameLine(windowWidth - badgeWidth - 25);
							ImGui::PushStyleColor(ImGuiCol_Text, badgeColor);
							ImGui::Text("%s", bindingBadge.c_str());
							ImGui::PopStyleColor();
						}

						ImGui::EndChild();
						ImGui::EndTabItem();
					}
				}

				ImGui::EndTabBar();
			}
		}
		else
		{
			ImGui::TextWrapped("Select a context from the left to view actions.");
		}
	}

	ImGui::NextColumn();

	// === RIGHT COLUMN: Bindings for selected action ===
	ImGui::Text("Bindings");
	ImGui::Separator();
	ImGui::BeginChild("Bindings", ImVec2(0, 0), true);

	if (g_selectedAction)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.8f, 0.0f, 1.0f));
		ImGui::TextWrapped("%s", g_selectedAction->actionName.c_str());
		ImGui::PopStyleColor();
		ImGui::Separator();
		ImGui::Spacing();

		if (g_selectedAction->bindings.empty())
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.0f, 1.0f)); // Orange
			ImGui::TextWrapped("No bindings assigned [-]");
			ImGui::PopStyleColor();
			ImGui::Spacing();
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
			ImGui::TextWrapped("Click 'Capture Input' below to add a binding");
			ImGui::PopStyleColor();
		}
		else
		{
			for (size_t i = 0; i < g_selectedAction->bindings.size(); ++i)
			{
				const auto& binding = g_selectedAction->bindings[i];

				// Use friendly name with device info
				std::string friendlyName = InputIdToFriendlyName(binding.inputId);

				ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.53f, 1.0f)); // Green
				ImGui::BulletText("%s", friendlyName.c_str());
				ImGui::PopStyleColor();

				ImGui::SameLine(ImGui::GetWindowWidth() - 80);
				ImGui::PushID((int)i);
				if (ImGui::SmallButton("Remove"))
				{
					g_profile.RemoveBinding(g_selectedAction->actionMap, g_selectedAction->actionName, i);
					// Refresh the selected action
					auto allActions = g_profile.GetActions();
					for (auto& a : allActions)
					{
						if (a.actionMap == g_selectedAction->actionMap && a.actionName == g_selectedAction->actionName)
						{
							*g_selectedAction = a;
							break;
						}
					}
				}
				ImGui::PopID();
			}
		}
	}
	else if (g_selectedCatalogEntry)
	{
		// Show unbound catalog entry
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.8f, 0.0f, 1.0f));
		ImGui::TextWrapped("%s", g_selectedCatalogEntry->description.c_str());
		ImGui::PopStyleColor();
		ImGui::Separator();
		ImGui::Spacing();

		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.0f, 1.0f)); // Orange
		ImGui::TextWrapped("No bindings assigned [-]");
		ImGui::PopStyleColor();
		ImGui::Spacing();
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
		ImGui::TextWrapped("This action is not yet in your profile. Click 'Capture Input' below to add a binding.");
		ImGui::PopStyleColor();
	}
	else
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
		ImGui::TextWrapped("Select an action from the list to view or edit its bindings");
		ImGui::PopStyleColor();
	}

	ImGui::EndChild();
	ImGui::Columns(1);

	ImGui::EndChild(); // Content

	// Bottom bar: Input capture
	ImGui::Separator();
	ImGui::Spacing();

	// Show status message if active
	if (!g_statusMessage.empty())
	{
		float elapsed = (float)ImGui::GetTime() - g_statusMessageTime;
		if (elapsed < g_statusMessageDuration)
		{
			float alpha = 1.0f - (elapsed / g_statusMessageDuration);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.53f, alpha)); // Green fade
			ImGui::Text("%s", g_statusMessage.c_str());
			ImGui::PopStyleColor();
		}
		else
		{
			g_statusMessage.clear();
		}
	}
	else
	{
		// Show catalog count when no status message is active
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
		ImGui::Text("Master Catalog: %d actions | Loaded Profile: %d actions", 
			(int)g_masterCatalog.size(), 
			(int)g_profile.GetActions().size());
		ImGui::PopStyleColor();
	}

	if (g_selectedAction || g_selectedCatalogEntry)
	{
		std::string actionName = g_selectedAction ? g_selectedAction->actionName : g_selectedCatalogEntry->description;
		ImGui::Text("Add new binding to: %s", actionName.c_str());

		ImGui::BeginGroup();
		if (g_isCapturing)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.3f, 0.0f, 0.6f));
			if (ImGui::Button("[Stop Capturing]", ImVec2(150, 30)))
			{
				g_isCapturing = false;
				g_capturedInput[0] = '\0';
			}
			ImGui::PopStyleColor();
		}
		else
		{
			if (ImGui::Button("Capture Input", ImVec2(150, 30)))
			{
				g_isCapturing = true;
				g_isListening = false; // Can't listen while capturing
				g_capturedInput[0] = '\0';
			}
		}

		ImGui::SameLine();

		if (g_capturedInput[0] != '\0')
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.53f, 1.0f));
			ImGui::Text("Captured: %s", g_capturedInput);
			ImGui::PopStyleColor();

			ImGui::SameLine();

			if (ImGui::Button("Apply", ImVec2(80, 30)))
			{
				if (g_selectedAction)
				{
					// Use the raw input ID captured from DirectInput
					g_profile.AddBinding(g_selectedAction->actionMap, g_selectedAction->actionName, g_capturedInputId);

					// Force refresh of the entire action list
					RefreshActionList();

					// Re-find the selected action in the refreshed list
					bool found = false;
					for (auto& a : g_filteredActions)
					{
						if (a.actionMap == g_selectedAction->actionMap && a.actionName == g_selectedAction->actionName)
						{
							g_selectedAction = &a;
							found = true;
							break;
						}
					}

					if (!found)
					{
						// If not found in filtered list, search in full profile
						const auto& allActions = g_profile.GetActions();
						for (const auto& a : allActions)
						{
							if (a.actionMap == g_selectedAction->actionMap && a.actionName == g_selectedAction->actionName)
							{
								// Copy to filtered actions and point to it
								g_filteredActions.push_back(a);
								g_selectedAction = &g_filteredActions.back();
								break;
							}
						}
					}
				}
				else if (g_selectedCatalogEntry)
				{
					// Create a new action from the catalog entry
					// Use the actual actionmap from the catalog (e.g., "seat_general", "spaceship_weapons")
					std::string actionMap = g_selectedCatalogEntry->actionMap;
					// Use the actual SC action name from catalog (e.g., "v_eject")
					std::string actionName = g_selectedCatalogEntry->actionName;

					// Add the binding to the profile
					bool success = g_profile.AddBinding(actionMap, actionName, g_capturedInputId);

					// DEBUG: Immediately save to disk to persist the change
					if (success && !g_settings.mappingsFolder.empty())
					{
						g_profile.SaveToMappingsFolder("test_binding.xml");
					}

					if (!success)
					{
						g_statusMessage = "Error: Failed to add binding!";
						g_statusMessageTime = (float)ImGui::GetTime();
					}
					else
					{
						// Binding added successfully - now update the UI
						// Force a complete refresh
						RefreshActionList();

						// Find the newly created/updated action directly from the profile
						const auto& allActionsAfterRefresh = g_profile.GetActions();
						bool found = false;

						for (const auto& a : allActionsAfterRefresh)
						{
							if (a.actionMap == actionMap && a.actionName == actionName)
							{
								// Check if it's already in filtered actions
								bool inFiltered = false;
								for (auto& fa : g_filteredActions)
								{
									if (fa.actionMap == actionMap && fa.actionName == actionName)
									{
										// Update it with the latest data
										fa = a;
										g_selectedAction = &fa;
										g_selectedCatalogEntry = nullptr;
										inFiltered = true;
										found = true;
										break;
									}
								}

								if (!inFiltered)
								{
									// Not in filtered list, add it
									g_filteredActions.push_back(a);
									g_selectedAction = &g_filteredActions.back();
									g_selectedCatalogEntry = nullptr;
									found = true;
								}
								break;
							}
						}

						if (!found)
						{
							g_statusMessage = "Error: Action created but not found! Map=" + actionMap + ", Name=" + actionName;
							g_statusMessageTime = (float)ImGui::GetTime();
						}
					}
				}

				// Clear capture state
				g_capturedInput[0] = '\0';
				g_capturedInputId.clear();
				g_isCapturing = false;

				// Show success message only if no error was already set
				if (g_statusMessage.find("Error") == std::string::npos)
				{
					g_statusMessage = "Binding added successfully!";
					g_statusMessageTime = (float)ImGui::GetTime();
				}
			}

			ImGui::SameLine();
			if (ImGui::Button("Cancel", ImVec2(80, 30)))
			{
				g_capturedInput[0] = '\0';
				g_capturedInputId.clear();
			}
		}
		else if (g_isCapturing)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.65f, 0.0f, 1.0f));
			ImGui::Text("Press any key, mouse button, or controller button...");
			ImGui::PopStyleColor();
		}

		ImGui::EndGroup();
	}
	else
	{
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f));
		ImGui::Text("Select an action to add bindings");
		ImGui::PopStyleColor();
	}

	ImGui::End();
}
