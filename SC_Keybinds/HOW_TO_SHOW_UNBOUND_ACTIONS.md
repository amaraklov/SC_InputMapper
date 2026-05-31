# How to Show Unbound Actions with [-]

## Overview
The application now supports showing ALL possible Star Citizen actions, including unbound ones marked with `[-]` in orange/red color.

## Setup Required

To see unbound actions, you need to create a **Master Catalog** file that contains all possible actions from Star Citizen.

### Option 1: Generate from DefaultProfile.xml (Recommended)

1. **Locate Star Citizen's DefaultProfile.xml** (usually found in):
   ```
   C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\Data\Localization\english\DefaultProfile.xml
   ```
   Or wherever you installed Star Citizen.

2. **Add this line to your `SC_Keybinds.settings.ini` file**:
   ```ini
   master_catalog=path\to\master_catalog.xml
   ```

3. **Generate the master catalog** using one of these methods:

   **Method A: Use the application's menu** (if available):
   - File → Generate Master Catalog from XML
   - Select Star Citizen's DefaultProfile.xml
   - Save as `master_catalog.xml`

   **Method B: Manual command** (create a small utility program):
   ```cpp
   sc_keybinds::KeybindProfile profile;
   profile.UpdateMasterCatalogFromXml(
	   "C:\\Program Files\\Roberts Space Industries\\StarCitizen\\LIVE\\Data\\Localization\\english\\DefaultProfile.xml",
	   "master_catalog.xml"
   );
   ```

### Option 2: Create Master Catalog Manually

Create a file called `master_catalog.xml` with all action definitions (no bindings):

```xml
<?xml version="1.0" encoding="UTF-8"?>
<ActionMaps version="1">
  <actionmap name="spaceship_general">
	<action name="v_power_toggle">
	  <!-- No bindings in master catalog -->
	</action>
	<action name="v_toggle_landing_system">
	  <!-- No bindings in master catalog -->
	</action>
	<!-- ... more actions ... -->
  </actionmap>
  <!-- ... more actionmaps ... -->
</ActionMaps>
```

### Option 3: Use Existing Layout as Template

If you have a complete Star Citizen profile XML that has most actions defined:
1. Copy it to `master_catalog.xml`
2. Add to `SC_Keybinds.settings.ini`:
   ```ini
   master_catalog=master_catalog.xml
   ```

The application will load all action definitions and then merge your personal bindings on top.

## Settings File Format

Example `SC_Keybinds.settings.ini`:

```ini
# Path to your Star Citizen mappings folder
mappings_folder=C:\Users\YourName\AppData\Roberts Space Industries\StarCitizen\LIVE\Controls\Mappings

# Path to master catalog (shows all possible actions)
master_catalog=master_catalog.xml

# Optional: backup files
backup_xml=my_backup.xml
```

## How It Works

1. **Master Catalog Loads First**: All possible actions are loaded with NO bindings
2. **User Mappings Merge**: Your personal bindings from the mappings folder are merged in
3. **Result**: 
   - Actions with bindings show as `[1]`, `[2]`, etc. in green
   - Actions without bindings show as `[-]` in orange/red
   - You can click any `[-]` action and bind it using "Capture Input"

## Benefits

- See ALL Star Citizen actions, not just the ones you've bound
- Easily find and bind actions you didn't know existed
- Orange `[-]` markers make it obvious which actions need attention
- Complete visibility of the entire keybinding system

## Notes

- The master catalog is optional. Without it, only actions that have bindings will appear.
- The master catalog should be updated when Star Citizen adds new actions in patches.
- You can generate a new master catalog from Star Citizen's latest DefaultProfile.xml after each major update.
