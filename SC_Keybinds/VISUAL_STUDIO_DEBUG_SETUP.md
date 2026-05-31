# Visual Studio Debugger Setup

## Issue
Visual Studio may show "Cannot open include file: 'imgui.h'" errors due to stale IntelliSense cache.

## Solution

### Option 1: Reload the Solution File
1. **Close Visual Studio** completely
2. Open `C:\Users\amara\source\repos\SC_Keybinds\SC_Keybinds.sln` (the solution file)
3. Visual Studio will reload the project with the correct include paths
4. Press **F5** to build and debug

### Option 2: Clean and Rebuild in Visual Studio
1. In Visual Studio, go to **Build** menu
2. Click **Clean Solution**
3. Wait for clean to complete
4. Click **Build** → **Rebuild Solution**
5. Press **F5** to debug

### Option 3: Delete IntelliSense Cache
1. Close Visual Studio
2. Delete the `.vs` folder in `C:\Users\amara\source\repos\SC_Keybinds\.vs`
3. Reopen the solution file
4. Press **F5** to build and debug

## Verified Configuration

### Include Paths (correct)
- `$(ProjectDir)..\imgui`
- `$(ProjectDir)..\imgui\backends`

These resolve to:
- `C:\Users\amara\source\repos\SC_Keybinds\imgui`
- `C:\Users\amara\source\repos\SC_Keybinds\imgui\backends`

### ImGui Files
ImGui is compiled as part of the project (not a separate DLL) and works in both Debug and Release configurations.

### Debug Build
- **Output**: `C:\Users\amara\source\repos\SC_Keybinds\SC_Keybinds\x64\Debug\SC_Keybinds_ImGui.exe`
- **Intermediate files**: `C:\Users\amara\source\repos\SC_Keybinds\SC_Keybinds\x64\Debug\Intermediate\`

## Command Line Build (Always Works)
If Visual Studio continues to have issues, you can always build from PowerShell:

```powershell
cd "C:\Users\amara\source\repos\SC_Keybinds"
msbuild SC_Keybinds.sln /p:Configuration=Debug /p:Platform=x64 /t:Build
```

Then attach the debugger to the running process or launch manually and attach.

## Current Status
✅ Project builds successfully from command line
✅ ImGui headers are in the correct location
✅ Include paths are properly configured
✅ Solution file created for proper Visual Studio support

The build system is working correctly - Visual Studio just needs to reload the project configuration.
