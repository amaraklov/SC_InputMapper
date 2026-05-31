// SC_Keybinds.cpp : Defines the entry point for the application.
//

#include "framework.h"
#include "SC_Keybinds.h"
#include "Keybind_Functions.h"
#include "DirectInputCapture.h"
#include <commctrl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <shlwapi.h>
#include <gdiplus.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "msimg32.lib")

#define MAX_LOADSTRING 100

// Global Variables:
HINSTANCE hInst;
WCHAR szTitle[MAX_LOADSTRING];
WCHAR szWindowClass[MAX_LOADSTRING];

// Application state
sc_keybinds::KeybindProfile g_profile;
sc_keybinds::LocalSettings g_settings;
std::unique_ptr<DirectInputCapture> g_directInput;
bool g_capturingInput = false;
std::string g_capturedInputId;

// Window handles
HWND g_hMainWnd = nullptr;
HWND g_hActionList = nullptr;
HWND g_hSearchEdit = nullptr;
HWND g_hInputEdit = nullptr;
HWND g_hCaptureBtn = nullptr;
HWND g_hApplyBtn = nullptr;
HWND g_hBindingsList = nullptr;
HWND g_hStatusText = nullptr;

// Theme colors
COLORREF g_colorBackground = RGB(10, 15, 25);
COLORREF g_colorPanel = RGB(15, 20, 35);
COLORREF g_colorBorder = RGB(26, 58, 74);
COLORREF g_colorText = RGB(0, 212, 255);
COLORREF g_colorTextGreen = RGB(0, 255, 136);
COLORREF g_colorTextOrange = RGB(255, 165, 0);
HBRUSH g_hBrushBackground = nullptr;
HBRUSH g_hBrushPanel = nullptr;
HBRUSH g_hBrushEdit = nullptr;
HFONT g_hFont = nullptr;
HBITMAP g_hBackgroundImage = nullptr;

// Forward declarations
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);
void                CreateControls(HWND hWnd);
void                InitializeTheme();
void                CleanupTheme();
void                LoadBackgroundImage();
HBITMAP             LoadImageFromFile(const wchar_t* filename);
void                RefreshActionList(const std::wstring& searchFilter = L"");
void                RefreshBindingsList();
void                LoadSettings();
void                SaveSettings();
void                LoadKeybinds();
void                SaveKeybinds();
std::wstring        StringToWString(const std::string& str);
std::string         WStringToString(const std::wstring& wstr);
void                CaptureInput();
void                ApplyBinding();
void                SetStatusText(const std::wstring& text);
void                InitializeDirectInput(HWND hWnd);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // Initialize common controls
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    // Initialize theme
    InitializeTheme();

    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_SCKEYBINDS, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    if (!InitInstance (hInstance, nCmdShow))
    {
        CleanupTheme();
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_SCKEYBINDS));

    MSG msg;

    while (GetMessage(&msg, nullptr, 0, 0))
    {
        if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    CleanupTheme();
    return (int) msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = 0;
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_SCKEYBINDS));
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = g_hBrushBackground;
    wcex.lpszMenuName   = MAKEINTRESOURCEW(IDC_SCKEYBINDS);
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
   hInst = hInstance;

   HWND hWnd = CreateWindowW(szWindowClass, L"Star Citizen Keybind Manager", 
       WS_OVERLAPPEDWINDOW,
       CW_USEDEFAULT, 0, 1200, 800, nullptr, nullptr, hInstance, nullptr);

   if (!hWnd)
   {
      return FALSE;
   }

   g_hMainWnd = hWnd;

   ShowWindow(hWnd, nCmdShow);
   UpdateWindow(hWnd);

   return TRUE;
}

void InitializeTheme()
{
    // Create brushes for dark theme
    g_hBrushBackground = CreateSolidBrush(g_colorBackground);
    g_hBrushPanel = CreateSolidBrush(g_colorPanel);
    g_hBrushEdit = CreateSolidBrush(RGB(10, 21, 32));

    // Create font
    g_hFont = CreateFontW(
        16,                        // Height
        0,                         // Width
        0,                         // Escapement
        0,                         // Orientation
        FW_NORMAL,                 // Weight
        FALSE,                     // Italic
        FALSE,                     // Underline
        FALSE,                     // StrikeOut
        DEFAULT_CHARSET,           // CharSet
        OUT_DEFAULT_PRECIS,        // OutputPrecision
        CLIP_DEFAULT_PRECIS,       // ClipPrecision
        CLEARTYPE_QUALITY,         // Quality
        DEFAULT_PITCH | FF_DONTCARE, // PitchAndFamily
        L"Consolas"                // Font name
    );
}

void CleanupTheme()
{
    if (g_hBrushBackground) DeleteObject(g_hBrushBackground);
    if (g_hBrushPanel) DeleteObject(g_hBrushPanel);
    if (g_hBrushEdit) DeleteObject(g_hBrushEdit);
    if (g_hFont) DeleteObject(g_hFont);
    if (g_hBackgroundImage) DeleteObject(g_hBackgroundImage);
}

HBITMAP LoadImageFromFile(const wchar_t* filename)
{
    return (HBITMAP)LoadImageW(nullptr, filename, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
}

void LoadBackgroundImage()
{
    // Try to load background images from the executable directory
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    // Remove the filename to get directory
    wchar_t* lastSlash = wcsrchr(exePath, L'\\');
    if (lastSlash) *lastSlash = L'\0';

    const wchar_t* backgroundFiles[] = {
        L"\\background1.jpg",
        L"\\background2.jpg",
        L"\\background.jpg",
        L"\\sc_cockpit_1.jpg",
        L"\\sc_cockpit_2.jpg"
    };

    for (const wchar_t* filename : backgroundFiles)
    {
        std::wstring fullPath = exePath + std::wstring(filename);
        g_hBackgroundImage = LoadImageFromFile(fullPath.c_str());
        if (g_hBackgroundImage)
        {
            break;
        }
    }
}

void CreateControls(HWND hWnd)
{
    LoadBackgroundImage();

    // Set custom font for all controls
    HFONT hFont = g_hFont;

    // Search box label
    HWND hSearchLabel = CreateWindowW(L"STATIC", L"Search:", WS_CHILD | WS_VISIBLE,
        10, 10, 60, 20, hWnd, nullptr, hInst, nullptr);
    SendMessage(hSearchLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    g_hSearchEdit = CreateWindowW(L"EDIT", L"", 
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        75, 10, 300, 25, hWnd, (HMENU)IDC_SEARCH_EDIT, hInst, nullptr);
    SendMessage(g_hSearchEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Actions list (ListView)
    g_hActionList = CreateWindowW(WC_LISTVIEW, L"", 
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        10, 45, 700, 500, hWnd, (HMENU)IDC_ACTION_LIST, hInst, nullptr);

    // Setup ListView columns
    LVCOLUMNW lvc = {};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;
    lvc.cx = 150;
    lvc.pszText = (LPWSTR)L"Action Map";
    ListView_InsertColumn(g_hActionList, 0, &lvc);

    lvc.cx = 300;
    lvc.pszText = (LPWSTR)L"Function";
    ListView_InsertColumn(g_hActionList, 1, &lvc);

    lvc.cx = 240;
    lvc.pszText = (LPWSTR)L"Bindings";
    ListView_InsertColumn(g_hActionList, 2, &lvc);

    ListView_SetExtendedListViewStyle(g_hActionList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    // Set ListView colors for dark theme
    ListView_SetBkColor(g_hActionList, g_colorPanel);
    ListView_SetTextBkColor(g_hActionList, g_colorPanel);
    ListView_SetTextColor(g_hActionList, g_colorTextGreen);

    // Right panel - Bindings
    HWND hBindingsLabel = CreateWindowW(L"STATIC", L"Current Bindings:", WS_CHILD | WS_VISIBLE,
        730, 45, 150, 20, hWnd, nullptr, hInst, nullptr);
    SendMessage(hBindingsLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    g_hBindingsList = CreateWindowW(WC_LISTVIEW, L"", 
        WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
        730, 70, 440, 200, hWnd, (HMENU)IDC_BINDINGS_LIST, hInst, nullptr);

    lvc.cx = 60;
    lvc.pszText = (LPWSTR)L"Slot";
    ListView_InsertColumn(g_hBindingsList, 0, &lvc);

    lvc.cx = 370;
    lvc.pszText = (LPWSTR)L"Input";
    ListView_InsertColumn(g_hBindingsList, 1, &lvc);

    ListView_SetExtendedListViewStyle(g_hBindingsList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    ListView_SetBkColor(g_hBindingsList, g_colorPanel);
    ListView_SetTextBkColor(g_hBindingsList, g_colorPanel);
    ListView_SetTextColor(g_hBindingsList, g_colorText);

    // Input controls
    HWND hInputLabel = CreateWindowW(L"STATIC", L"Input ID:", WS_CHILD | WS_VISIBLE,
        730, 285, 70, 20, hWnd, nullptr, hInst, nullptr);
    SendMessage(hInputLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    g_hInputEdit = CreateWindowW(L"EDIT", L"", 
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        810, 283, 360, 25, hWnd, (HMENU)IDC_INPUT_EDIT, hInst, nullptr);
    SendMessage(g_hInputEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

    g_hCaptureBtn = CreateWindowW(L"BUTTON", L"⚡ Capture Input", 
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
        730, 320, 200, 35, hWnd, (HMENU)IDC_CAPTURE_BTN, hInst, nullptr);
    SendMessage(g_hCaptureBtn, WM_SETFONT, (WPARAM)hFont, TRUE);

    g_hApplyBtn = CreateWindowW(L"BUTTON", L"✓ Apply Binding", 
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
        940, 320, 230, 35, hWnd, (HMENU)IDC_APPLY_BTN, hInst, nullptr);
    SendMessage(g_hApplyBtn, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Status text
    g_hStatusText = CreateWindowW(L"STATIC", L"Ready", 
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        730, 365, 440, 180, hWnd, (HMENU)IDC_STATUS_TEXT, hInst, nullptr);
    SendMessage(g_hStatusText, WM_SETFONT, (WPARAM)hFont, TRUE);

    // Load settings and keybinds
    LoadSettings();
    LoadKeybinds();
    RefreshActionList();
}

void RefreshActionList(const std::wstring& searchFilter)
{
    ListView_DeleteAllItems(g_hActionList);

    const auto& actions = g_profile.GetActions();
    std::string searchStr = WStringToString(searchFilter);
    std::transform(searchStr.begin(), searchStr.end(), searchStr.begin(), ::tolower);

    int index = 0;
    for (const auto& action : actions)
    {
        // Apply search filter
        if (!searchFilter.empty())
        {
            std::string actionName = action.actionName;
            std::string actionMap = action.actionMap;
            std::transform(actionName.begin(), actionName.end(), actionName.begin(), ::tolower);
            std::transform(actionMap.begin(), actionMap.end(), actionMap.begin(), ::tolower);

            if (actionName.find(searchStr) == std::string::npos && 
                actionMap.find(searchStr) == std::string::npos)
            {
                continue;
            }
        }

        LVITEMW lvi = {};
        lvi.mask = LVIF_TEXT | LVIF_PARAM;
        lvi.iItem = index;
        lvi.iSubItem = 0;
        lvi.lParam = (LPARAM)index;

        std::wstring wActionMap = StringToWString(action.actionMap);
        lvi.pszText = (LPWSTR)wActionMap.c_str();
        int itemIndex = ListView_InsertItem(g_hActionList, &lvi);

        std::wstring wActionName = StringToWString(action.actionName);
        ListView_SetItemText(g_hActionList, itemIndex, 1, (LPWSTR)wActionName.c_str());

        // Build bindings string
        std::wstring bindingsStr;
        for (size_t i = 0; i < action.bindings.size(); ++i)
        {
            if (i > 0) bindingsStr += L", ";
            bindingsStr += StringToWString(action.bindings[i].inputId);
        }
        if (bindingsStr.empty()) bindingsStr = L"[UNBOUND]";

        ListView_SetItemText(g_hActionList, itemIndex, 2, (LPWSTR)bindingsStr.c_str());

        index++;
    }
}

void RefreshBindingsList()
{
    ListView_DeleteAllItems(g_hBindingsList);

    int selectedIndex = ListView_GetNextItem(g_hActionList, -1, LVNI_SELECTED);
    if (selectedIndex == -1) return;

    LVITEMW lvi = {};
    lvi.mask = LVIF_PARAM;
    lvi.iItem = selectedIndex;
    ListView_GetItem(g_hActionList, &lvi);

    const auto& actions = g_profile.GetActions();

    // Find the actual action based on search filter
    std::wstring searchText;
    WCHAR buffer[256];
    GetWindowTextW(g_hSearchEdit, buffer, 256);
    searchText = buffer;

    std::string searchStr = WStringToString(searchText);
    std::transform(searchStr.begin(), searchStr.end(), searchStr.begin(), ::tolower);

    int actualIndex = 0;
    const sc_keybinds::ActionBinding* selectedAction = nullptr;

    for (const auto& action : actions)
    {
        if (!searchText.empty())
        {
            std::string actionName = action.actionName;
            std::string actionMap = action.actionMap;
            std::transform(actionName.begin(), actionName.end(), actionName.begin(), ::tolower);
            std::transform(actionMap.begin(), actionMap.end(), actionMap.begin(), ::tolower);

            if (actionName.find(searchStr) == std::string::npos && 
                actionMap.find(searchStr) == std::string::npos)
            {
                continue;
            }
        }

        if (actualIndex == selectedIndex)
        {
            selectedAction = &action;
            break;
        }
        actualIndex++;
    }

    if (!selectedAction) return;

    // Display bindings
    for (size_t i = 0; i < selectedAction->bindings.size(); ++i)
    {
        LVITEMW lvi = {};
        lvi.mask = LVIF_TEXT;
        lvi.iItem = static_cast<int>(i);
        lvi.iSubItem = 0;

        std::wstring slotStr = std::to_wstring(i);
        lvi.pszText = (LPWSTR)slotStr.c_str();
        int itemIndex = ListView_InsertItem(g_hBindingsList, &lvi);

        std::wstring inputStr = StringToWString(selectedAction->bindings[i].inputId);
        ListView_SetItemText(g_hBindingsList, itemIndex, 1, (LPWSTR)inputStr.c_str());
    }

    // Update status text
    std::wstring statusText = L"Selected: ";
    statusText += StringToWString(selectedAction->actionMap);
    statusText += L" -> ";
    statusText += StringToWString(selectedAction->actionName);
    statusText += L"\n\nBindings: ";
    statusText += std::to_wstring(selectedAction->bindings.size());

    if (g_directInput && g_directInput->GetDeviceCount() > 0)
    {
        statusText += L"\n\nDirectInput Devices: ";
        statusText += std::to_wstring(g_directInput->GetDeviceCount());
        auto deviceNames = g_directInput->GetDeviceNames();
        for (const auto& name : deviceNames)
        {
            statusText += L"\n  - " + StringToWString(name);
        }
    }

    SetWindowTextW(g_hStatusText, statusText.c_str());
}

void LoadSettings()
{
    char exePath[MAX_PATH];
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    PathRemoveFileSpecA(exePath);
    std::string settingsPath = std::string(exePath) + "\\SC_Keybinds.settings.ini";

    std::string error;
    if (!sc_keybinds::LoadLocalSettings(settingsPath, &g_settings, &error))
    {
        // Use defaults
        g_settings.mappingsFolder = sc_keybinds::KeybindProfile::DefaultMappingsFolder();
    }
}

void SaveSettings()
{
    char exePath[MAX_PATH];
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    PathRemoveFileSpecA(exePath);
    std::string settingsPath = std::string(exePath) + "\\SC_Keybinds.settings.ini";

    std::string error;
    sc_keybinds::SaveLocalSettings(settingsPath, g_settings, &error);
}

void LoadKeybinds()
{
    std::string error;
    if (!g_settings.mappingsFolder.empty())
    {
        if (g_profile.LoadFromMappingsFolder(g_settings.mappingsFolder, &error))
        {
            SetStatusText(L"Loaded keybinds successfully");
        }
        else
        {
            SetStatusText(L"Failed to load keybinds: " + StringToWString(error));
        }
    }
}

void SaveKeybinds()
{
    if (g_settings.mappingsFolder.empty())
    {
        MessageBoxW(g_hMainWnd, L"No mappings folder configured", L"Error", MB_OK | MB_ICONERROR);
        return;
    }

    std::string outputPath = g_settings.mappingsFolder + "\\custom_profile.xml";
    std::string error;

    if (g_profile.SaveToXmlFile(outputPath, &error))
    {
        MessageBoxW(g_hMainWnd, L"Saved successfully!", L"Success", MB_OK | MB_ICONINFORMATION);
    }
    else
    {
        MessageBoxW(g_hMainWnd, StringToWString(error).c_str(), L"Error", MB_OK | MB_ICONERROR);
    }
}

void CaptureInput()
{
    g_capturingInput = true;
    g_capturedInputId.clear();
    SetWindowTextW(g_hCaptureBtn, L"Press any key/button...");
    SetWindowTextW(g_hInputEdit, L"");
    SetStatusText(L"Waiting for input... (Press ESC to cancel)");
    SetFocus(g_hMainWnd);
}

void ApplyBinding()
{
    WCHAR inputBuffer[256];
    GetWindowTextW(g_hInputEdit, inputBuffer, 256);
    std::string inputId = WStringToString(inputBuffer);

    if (inputId.empty())
    {
        MessageBoxW(g_hMainWnd, L"Please enter or capture an input ID", L"Error", MB_OK | MB_ICONWARNING);
        return;
    }

    int selectedIndex = ListView_GetNextItem(g_hActionList, -1, LVNI_SELECTED);
    if (selectedIndex == -1)
    {
        MessageBoxW(g_hMainWnd, L"Please select a function first", L"Error", MB_OK | MB_ICONWARNING);
        return;
    }

    // Get the selected action
    std::wstring searchText;
    WCHAR buffer[256];
    GetWindowTextW(g_hSearchEdit, buffer, 256);
    searchText = buffer;

    std::string searchStr = WStringToString(searchText);
    std::transform(searchStr.begin(), searchStr.end(), searchStr.begin(), ::tolower);

    const auto& actions = g_profile.GetActions();
    int actualIndex = 0;
    const sc_keybinds::ActionBinding* selectedAction = nullptr;

    for (const auto& action : actions)
    {
        if (!searchText.empty())
        {
            std::string actionName = action.actionName;
            std::string actionMap = action.actionMap;
            std::transform(actionName.begin(), actionName.end(), actionName.begin(), ::tolower);
            std::transform(actionMap.begin(), actionMap.end(), actionMap.begin(), ::tolower);

            if (actionName.find(searchStr) == std::string::npos && 
                actionMap.find(searchStr) == std::string::npos)
            {
                continue;
            }
        }

        if (actualIndex == selectedIndex)
        {
            selectedAction = &action;
            break;
        }
        actualIndex++;
    }

    if (!selectedAction)
    {
        MessageBoxW(g_hMainWnd, L"Could not find selected action", L"Error", MB_OK | MB_ICONERROR);
        return;
    }

    // Add binding to first available slot or create new
    std::string error;
    if (!g_profile.AddBinding(selectedAction->actionMap, selectedAction->actionName, inputId, &error))
    {
        MessageBoxW(g_hMainWnd, StringToWString(error).c_str(), L"Error", MB_OK | MB_ICONERROR);
        return;
    }

    RefreshActionList(searchText);
    RefreshBindingsList();
    SetStatusText(L"Binding applied successfully!");
}

void SetStatusText(const std::wstring& text)
{
    SetWindowTextW(g_hStatusText, text.c_str());
}

void InitializeDirectInput(HWND hWnd)
{
    g_directInput = std::make_unique<DirectInputCapture>();

    std::string error;
    if (!g_directInput->Initialize(hWnd, &error))
    {
        SetStatusText(L"DirectInput initialization failed: " + StringToWString(error));
        g_directInput.reset();
        return;
    }

    if (!g_directInput->EnumerateDevices(&error))
    {
        SetStatusText(L"Failed to enumerate devices: " + StringToWString(error));
        g_directInput.reset();
        return;
    }

    int deviceCount = g_directInput->GetDeviceCount();
    if (deviceCount > 0)
    {
        // Start polling timer
        SetTimer(hWnd, IDT_DIRECTINPUT_POLL, 33, nullptr); // 30Hz polling

        g_directInput->StartCapture([](const DirectInputCapture::InputEvent& event) {
            if (g_capturingInput)
            {
                g_capturedInputId = event.inputId;
                g_capturingInput = false;
                PostMessage(g_hMainWnd, WM_USER + 1, 0, 0);
            }
        });

        SetStatusText(L"DirectInput initialized: " + std::to_wstring(deviceCount) + L" device(s)");
    }
}

std::wstring StringToWString(const std::string& str)
{
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &result[0], size);
    return result;
}

std::string WStringToString(const std::wstring& wstr)
{
    if (wstr.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &result[0], size, nullptr, nullptr);
    return result;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        CreateControls(hWnd);
        InitializeDirectInput(hWnd);
        break;

    case WM_CTLCOLORSTATIC:
        {
            HDC hdcStatic = (HDC)wParam;
            SetTextColor(hdcStatic, g_colorText);
            SetBkColor(hdcStatic, g_colorBackground);
            return (INT_PTR)g_hBrushBackground;
        }

    case WM_CTLCOLOREDIT:
        {
            HDC hdcEdit = (HDC)wParam;
            SetTextColor(hdcEdit, g_colorTextGreen);
            SetBkColor(hdcEdit, RGB(10, 21, 32));
            return (INT_PTR)g_hBrushEdit;
        }

    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rect;
            GetClientRect(hWnd, &rect);

            if (g_hBackgroundImage)
            {
                // Draw background image
                HDC hdcMem = CreateCompatibleDC(hdc);
                HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, g_hBackgroundImage);

                BITMAP bm;
                GetObject(g_hBackgroundImage, sizeof(bm), &bm);

                // Stretch to fit window
                StretchBlt(hdc, 0, 0, rect.right, rect.bottom,
                    hdcMem, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);

                SelectObject(hdcMem, hOldBitmap);
                DeleteDC(hdcMem);

                // Add dark overlay
                HBRUSH hOverlay = CreateSolidBrush(RGB(5, 10, 15));
                BLENDFUNCTION blend = { AC_SRC_OVER, 0, 128, 0 };

                // Create compatible DC for alpha blending
                HDC hdcOverlay = CreateCompatibleDC(hdc);
                HBITMAP hbmOverlay = CreateCompatibleBitmap(hdc, rect.right, rect.bottom);
                HBITMAP hOldOverlay = (HBITMAP)SelectObject(hdcOverlay, hbmOverlay);

                FillRect(hdcOverlay, &rect, hOverlay);
                AlphaBlend(hdc, 0, 0, rect.right, rect.bottom, hdcOverlay, 0, 0, rect.right, rect.bottom, blend);

                SelectObject(hdcOverlay, hOldOverlay);
                DeleteObject(hbmOverlay);
                DeleteDC(hdcOverlay);
                DeleteObject(hOverlay);
            }
            else
            {
                // Fallback to solid color
                FillRect(hdc, &rect, g_hBrushBackground);
            }

            return 1;
        }

    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            int wmEvent = HIWORD(wParam);

            switch (wmId)
            {
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
                break;

            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;

            case IDM_LOAD_FOLDER:
                LoadKeybinds();
                RefreshActionList();
                break;

            case IDM_SAVE_XML:
                SaveKeybinds();
                break;

            case IDC_CAPTURE_BTN:
                CaptureInput();
                break;

            case IDC_APPLY_BTN:
                ApplyBinding();
                break;

            case IDC_SEARCH_EDIT:
                if (wmEvent == EN_CHANGE)
                {
                    WCHAR buffer[256];
                    GetWindowTextW(g_hSearchEdit, buffer, 256);
                    RefreshActionList(buffer);
                }
                break;

            default:
                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;

    case WM_NOTIFY:
        {
            LPNMHDR pnmhdr = (LPNMHDR)lParam;
            if (pnmhdr->idFrom == IDC_ACTION_LIST && pnmhdr->code == LVN_ITEMCHANGED)
            {
                LPNMLISTVIEW pnmlv = (LPNMLISTVIEW)lParam;
                if (pnmlv->uNewState & LVIS_SELECTED)
                {
                    RefreshBindingsList();
                }
            }
        }
        break;

    case WM_TIMER:
        if (wParam == IDT_DIRECTINPUT_POLL)
        {
            if (g_directInput)
            {
                g_directInput->Poll();
            }
        }
        break;

    case WM_USER + 1: // Input captured
        {
            SetWindowTextW(g_hInputEdit, StringToWString(g_capturedInputId).c_str());
            SetWindowTextW(g_hCaptureBtn, L"Capture Input");
            SetStatusText(L"Captured: " + StringToWString(g_capturedInputId));
        }
        break;

    case WM_KEYDOWN:
        if (g_capturingInput)
        {
            if (wParam == VK_ESCAPE)
            {
                g_capturingInput = false;
                SetWindowTextW(g_hCaptureBtn, L"Capture Input");
                SetStatusText(L"Capture cancelled");
            }
            else
            {
                // Convert virtual key to input ID
                std::string inputId = "kb1_";
                if (wParam >= 'A' && wParam <= 'Z')
                {
                    inputId += static_cast<char>('a' + (wParam - 'A'));
                }
                else if (wParam >= '0' && wParam <= '9')
                {
                    inputId += static_cast<char>(wParam);
                }
                else if (wParam == VK_SPACE) inputId += "space";
                else if (wParam == VK_RETURN) inputId += "enter";
                else if (wParam == VK_SHIFT) inputId += "lshift";
                else if (wParam == VK_CONTROL) inputId += "lctrl";
                else if (wParam == VK_MENU) inputId += "lalt";
                else if (wParam >= VK_F1 && wParam <= VK_F12)
                {
                    inputId += "f" + std::to_string((wParam - VK_F1) + 1);
                }
                else
                {
                    inputId = "kb1_key" + std::to_string(wParam);
                }

                g_capturedInputId = inputId;
                g_capturingInput = false;
                PostMessage(hWnd, WM_USER + 1, 0, 0);
            }
        }
        break;

    case WM_SIZE:
        // Resize controls
        if (wParam != SIZE_MINIMIZED)
        {
            RECT rc;
            GetClientRect(hWnd, &rc);

            // Resize action list
            if (g_hActionList)
            {
                MoveWindow(g_hActionList, 10, 45, rc.right - 500, rc.bottom - 60, TRUE);
            }
        }
        break;

    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            // Background already drawn in WM_ERASEBKGND
            EndPaint(hWnd, &ps);
        }
        break;

    case WM_DESTROY:
        if (g_directInput)
        {
            KillTimer(hWnd, IDT_DIRECTINPUT_POLL);
            g_directInput->Shutdown();
            g_directInput.reset();
        }
        SaveSettings();
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
