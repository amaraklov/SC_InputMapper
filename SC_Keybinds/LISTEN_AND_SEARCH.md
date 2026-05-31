# 🎧 Listen Feature & Natural Language Search Added!

## ✅ What's New

### 1. **🎧 Listen Button** - Find What a Key Does

Press the **🎧 Listen** button next to the search bar, then press any key/button to instantly find what action it's bound to!

**How it works:**
1. Click **🎧 Listen** button (turns green: "🎧 Listening...")
2. Press any keyboard key, mouse button, or joystick button
3. The action bound to that input is **automatically selected and highlighted**
4. If nothing is bound, no action is selected

**Perfect for:**
- "What does this button do?"
- Finding forgotten bindings
- Discovering conflicts
- Quick navigation

**UI Layout:**
```
┌─────────────────────────────────────────────────────────┐
│ 🔍 Search actions (gear, weapons, flight...)  🎧 Listen │
└─────────────────────────────────────────────────────────┘
```

### 2. **🔍 Natural Language Search** - Smart Synonyms

The search now understands common terms and expands them automatically!

**Examples:**

| You Type | It Also Searches For |
|----------|---------------------|
| `gear` | landing gear, gear toggle, wheels up, wheels down |
| `brake` | space brake, ground vehicle brake |
| `headlights` | toggle exterior lights, flashlight, lights |
| `ads` | aim down sights, secondary attack |
| `med pen` | medpen, heal self, medical |
| `autopilot` | cruise control, autoland |
| `landing request` | air traffic control, landing, request landing |

**Even Better:**
- Searches **individual words** too
- Example: typing "landing" finds "landing gear", "request landing", etc.
- Case-insensitive
- Instant filtering as you type

### Built-in Synonym Table

Located in `Keybind_Functions.cpp`, easily expandable:

```cpp
const std::vector<std::pair<std::string, std::vector<std::string>>> synonymTable = {
	{"gear down", {"landing gear", "gear", "gear toggle"}},
	{"wheels up", {"landing gear", "gear", "gear toggle"}},
	{"brake", {"space brake", "ground vehicle brake"}},
	{"headlights", {"toggle exterior lights", "flashlight", "lights"}},
	{"ads", {"aim down sights", "secondary attack"}},
	{"med pen", {"medpen", "heal self", "medical"}},
	// Add more here!
};
```

## 🎯 Usage Examples

### Find What "T" Does
1. Click **🎧 Listen**
2. Press **T** on keyboard
3. → Highlights "toggle chat" or whatever T is bound to

### Search for Landing Gear
**Before:** Had to type exact names like "v_landing_gear_toggle"
**Now:** Just type `gear` and it finds everything gear-related

### Quick Workflow
1. Search for action category: `weapons`
2. Find all weapon-related actions
3. Click **🎧 Listen** to check what your buttons do
4. Adjust bindings as needed

## 🎨 Visual Feedback

**Listen Button States:**
- **Normal**: `🎧 Listen` (gray button)
- **Active**: `🎧 Listening...` (green glowing button)
- **Tooltip**: "Press any key/button/axis to find what action it's bound to"

**When Listening:**
- Button pulses green
- Waits for ANY input (keyboard, mouse, joystick, axes, POV hats)
- Cancels capture mode if active
- Click button again to cancel

## 🔧 Technical Details

### Listen Mode Implementation
```cpp
void OnCapturedInput(const DirectInputCapture::InputEvent& evt)
{
	if (g_isListening) {
		// Search all filtered actions for this input ID
		for (auto& action : g_filteredActions) {
			for (const auto& binding : action.bindings) {
				if (binding.inputId == evt.inputId) {
					g_selectedAction = &action;  // Auto-select!
					break;
				}
			}
		}
		g_isListening = false;
	}
}
```

### Natural Language Search
Already implemented via `ExpandSearchTerms()` in `Keybind_Functions.cpp`:
- Expands synonyms
- Tokenizes input
- Searches all expanded terms
- Returns matching actions

## 🚀 Benefits

### Listen Feature Benefits:
✅ **Instant discovery** - "What does this do?"
✅ **No typing needed** - Just press the key
✅ **Works with everything** - Keyboard, mouse, joystick, axes, POV hats
✅ **Visual feedback** - Green button shows it's active
✅ **Quick navigation** - Jump straight to the bound action

### Smart Search Benefits:
✅ **Natural queries** - Type like you think
✅ **Fewer keystrokes** - `gear` instead of `v_landing_gear_toggle`
✅ **Discoverability** - Find related actions easily
✅ **Beginner-friendly** - Don't need to know exact names
✅ **Extensible** - Easy to add more synonyms

## 🎮 Real-World Use Cases

### Scenario 1: New HOTAS Setup
"I just plugged in my HOTAS. What are all these buttons doing?"
1. Click **🎧 Listen**
2. Press each button on your stick
3. See what they're bound to
4. Reassign as needed

### Scenario 2: Forgotten Bindings
"I know I bound something to Alt+G but forgot what"
1. Click **🎧 Listen**
2. Press **Alt+G**
3. → Shows the bound action immediately

### Scenario 3: Quick Search
"Where's the landing gear control?"
1. Type `gear` in search
2. Instantly see all gear-related actions
3. No need to browse 400+ actions

## 🔮 Future Enhancements

Possible additions:
- **Conflict detection** in Listen mode (show if multiple actions use same key)
- **History** of listened inputs
- **"Show all uses"** button to find ALL actions using a specific input
- **More synonyms** - community-driven synonym database
- **Fuzzy search** - typo tolerance

## 📝 Adding More Synonyms

To add your own search terms, edit `Keybind_Functions.cpp` line ~237:

```cpp
{"landing", {"landing gear", "gear", "wheels"}},
{"shoot", {"fire weapon", "attack", "primary fire"}},
{"jump", {"eva boost", "boost"}},
// Add yours here!
```

Then rebuild. The search will immediately understand your new terms!

---

**Both features are live and ready to use!** 🎉

Type `gear` to test smart search, or click 🎧 Listen and press a key to test reverse lookup!
