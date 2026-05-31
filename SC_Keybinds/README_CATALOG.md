# Master Catalog Setup

## Quick Start

To see ALL Star Citizen actions (including unbound ones marked with `[-]`):

1. Copy Star Citizen's `defaultProfile.xml` to the same folder as `SC_Keybinds_ImGui.exe`
2. Restart the application

That's it!

## Where to Find defaultProfile.xml

Star Citizen's default profile is located at:
```
C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\Data\Localization\english\defaultProfile.xml
```

Or for PTU:
```
C:\Program Files\Roberts Space Industries\StarCitizen\PTU\Data\Localization\english\defaultProfile.xml
```

## How It Works

### Without defaultProfile.xml:
- Only shows actions you've already bound
- Example: If you've bound 50 keys, you see 50 actions

### With defaultProfile.xml:
- Shows ALL ~1000+ Star Citizen actions
- Bound actions show: `[1]`, `[2]`, etc. in **green**
- Unbound actions show: `[-]` in **orange/red**
- You can click any `[-]` action and bind it

## Updating When Star Citizen Updates

When Star Citizen releases a new patch with new actions:

1. Copy the NEW `defaultProfile.xml` from Star Citizen's folder
2. Paste it next to your `SC_Keybinds_ImGui.exe` (overwrite the old one)
3. Click **File → Reload All** in the application

Done! New actions will appear with `[-]` markers.

## File Structure

```
SC_Keybinds_ImGui.exe
defaultProfile.xml          ← Put Star Citizen's default profile here
SC_Keybinds.settings.ini
```

## Notes

- The file MUST be named `defaultProfile.xml` (exact name)
- The file must be in the same folder as the EXE
- If the file is missing, the app still works but only shows actions you've already bound
- You can edit `defaultProfile.xml` to add/remove actions as needed
