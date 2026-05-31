# Star Citizen Keybind Manager - Native Windows Edition

## Features
✅ Dark cockpit-themed UI with background support
✅ Full DirectInput support (joysticks, HOTAS, gamepads)
✅ Search & filter functions
✅ Input capture for keyboard, mouse, and game controllers
✅ Load/Save Star Citizen XML keybind files
✅ No QT dependencies - pure native Windows

## Adding Background Images

To customize the background, place any of these image files in the same directory as the executable:

- `background1.jpg`
- `background2.jpg`
- `background.jpg`
- `sc_cockpit_1.jpg`
- `sc_cockpit_2.jpg`

The app will automatically load the first available image it finds.

### Recommended Images
- Star Citizen cockpit screenshots
- Space/sci-fi themed backgrounds
- Dark, atmospheric images work best
- Resolution: 1920x1080 or higher

### Where to Get Images
You can take screenshots in Star Citizen:
1. Press F12 in-game (screenshots saved to `StarCitizen\LIVE\screenshots`)
2. Find cockpit views or space scenes
3. Rename and copy to the exe directory

## Usage

1. **Launch the application**
   - The app will try to auto-load from: `C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\user\client\0\controls\mappings`

2. **Search for functions**
   - Type keywords in the search box (e.g., "landing gear", "weapon", "flight")

3. **View bindings**
   - Click any function in the list to see its current bindings

4. **Add/Change bindings**
   - Select a function
   - Click "⚡ Capture Input"
   - Press any key, mouse button, or joystick button
   - Click "✓ Apply Binding"

5. **Save changes**
   - File menu → Save XML
   - Creates `custom_profile.xml` in your mappings folder

## Dark Theme Colors
- Background: Deep space blue-black
- Text: Cyan (#00D4FF) for labels
- Bindings: Green (#00FF88) for active inputs
- Panels: Semi-transparent dark blue
- Alerts: Orange (#FFA500) for warnings

## DirectInput Devices
The app will automatically detect and support:
- Flight sticks (Thrustmaster, Logitech, etc.)
- HOTAS systems
- Gamepads (Xbox, PlayStation controllers)
- Custom HID devices
- Multiple devices simultaneously

Devices are polled at 30Hz for responsive input capture.

## File Locations
- Settings: `SC_Keybinds.settings.ini` (same directory as exe)
- Star Citizen mappings: `StarCitizen\LIVE\user\client\0\controls\mappings`
- Custom profiles saved as: `custom_profile.xml`

## Troubleshooting

**No background showing?**
- Make sure image files are in the same directory as the .exe
- Supported formats: JPG/JPEG only
- Check filename spelling matches exactly

**Can't capture joystick input?**
- Ensure DirectInput devices are connected before launching
- Check Windows Game Controllers (joy.cpl) to verify device is detected
- Try unplugging and reconnecting the device

**Can't load keybinds?**
- Verify Star Citizen installation path
- Check that XML files exist in mappings folder
- Look for error messages in the status area

## Credits
Built with:
- Native Win32 API
- DirectInput 8
- Modern C++17/20
- No external UI frameworks

Star Citizen © Cloud Imperium Games
