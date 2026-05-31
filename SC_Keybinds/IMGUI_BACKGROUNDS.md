# Adding Background Images to ImGui Version

## How to Add Star Citizen Cockpit Backgrounds

The ImGui version currently uses a solid dark blue-black background. To add a cockpit background image like the QT version had:

### Option 1: Simple Approach - Add Images to Exe Directory

Place any of these image files in the same directory as `SC_Keybinds_ImGui.exe`:

```
SC_Keybinds\x64\Debug\
├── SC_Keybinds_ImGui.exe
├── background.jpg         ← Your background image
├── background1.jpg        ← Alternative names
├── background2.jpg
├── sc_cockpit_1.jpg
└── sc_cockpit_2.jpg
```

The app will try to load them in that order.

### Where to Get Background Images

1. **Take Screenshots in Star Citizen:**
   - Press F12 in-game while in cockpit view
   - Screenshots saved to: `StarCitizen\LIVE\screenshots\`
   - Copy one and rename it to `background.jpg`

2. **Recommended Cockpit Views:**
   - Any ship cockpit interior
   - Stations or bridges of large ships
   - Dark space views through windows
   - Quantum travel views

3. **Image Specs:**
   - Format: JPG (smaller size) or PNG
   - Resolution: 1920x1080 or higher
   - Theme: Dark images work best with cyan/green UI

### Current Status

The ImGui version has a **TODO** for background image loading:

```cpp
void LoadBackgroundTexture(const char* filename)
{
	// TODO: Implement texture loading from file
	// This requires DirectXTex or STB image library
	// For now, we'll use solid color background
}
```

### To Implement (Quick Add):

We need to add either:
- **DirectXTex** (Microsoft's texture library)
- **STB_image.h** (single-header library, easiest)

Would you like me to implement background loading with STB_image? It's just a few lines of code!

### Alternative: Use DirectX Resource

We could also embed an image as a resource in the executable, but external files are more flexible.

## What the QT Version Had

The old QT version used CSS to set backgrounds:

```cpp
background-image: url(background.jpg);
background-repeat: no-repeat;
background-position: center;
```

ImGui uses DirectX textures instead, which gives better performance but requires loading the image into a DirectX shader resource view.

## Next Steps

1. **Quick win**: I can add STB_image support in ~5 minutes
2. **Or**: You can provide a background.jpg and I'll implement the loader
3. **Or**: Keep the solid dark background (still looks good!)

Let me know if you'd like me to add image loading! 🚀
