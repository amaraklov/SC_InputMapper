#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace sc_keybinds {

enum class DeviceType {
	Keyboard,
	Mouse,
	Gamepad,
	Unknown,
};

// Axis modifier settings (for joystick/gamepad axes)
struct AxisModifiers {
	float deadzone = 0.0f;      // Dead zone (0.0-1.0), default 0
	float curve = 1.0f;          // Response curve/exponent (0.1-3.0), default 1.0 (linear)
	bool inverted = false;       // Axis inversion, default false

	// Check if any modifiers are non-default
	bool HasModifiers() const {
		return deadzone > 0.0f || curve != 1.0f || inverted;
	}
};

struct Binding {
	std::string inputId;
	std::string displayName;
	DeviceType device = DeviceType::Unknown;

	// Optional axis modifiers (only used for axis inputs like js1_x, js1_y, etc.)
	std::optional<AxisModifiers> axisModifiers;

	// Helper to check if this is an axis binding
	bool IsAxis() const {
		return inputId.find("_x") != std::string::npos ||
			   inputId.find("_y") != std::string::npos ||
			   inputId.find("_z") != std::string::npos ||
			   inputId.find("_rotz") != std::string::npos ||
			   inputId.find("_rotx") != std::string::npos ||
			   inputId.find("_roty") != std::string::npos;
	}
};

struct ActionBinding {
	std::string actionMap;
	std::string actionName;
	std::string actionSubType;
	std::vector<Binding> bindings;
	std::vector<std::string> sourceFiles;
};

struct KeybindableFunction {
	std::string actionMap;
	std::string actionName;
	std::string actionSubType;
	std::size_t bindingCount = 0;
	std::vector<std::string> sourceFiles;
};

struct LocalSettings {
	std::string mappingsFolder;
	std::string masterCatalogPath;
	std::vector<std::string> backupXmlFiles;
	std::vector<std::string> comparisonXmlFiles;
	std::vector<std::string> catalogCsvFiles;
};

bool LoadLocalSettings(
	const std::string& settingsPath,
	LocalSettings* settings,
	std::string* errorMessage = nullptr);

bool SaveLocalSettings(
	const std::string& settingsPath,
	const LocalSettings& settings,
	std::string* errorMessage = nullptr);

class KeybindProfile {
public:
	static const char* DefaultMappingsFolder();

	void SetMappingsFolder(const std::string& mappingsFolder);
	const std::string& GetMappingsFolder() const;

	bool LoadFromXmlFile(const std::string& profilePath, std::string* errorMessage = nullptr);
	bool LoadFromMappingsFolder(const std::string& mappingsFolder, std::string* errorMessage = nullptr);
	bool LoadMasterCatalogFromXml(const std::string& catalogPath, std::string* errorMessage = nullptr);
	bool UpdateMasterCatalogFromXml(const std::string& xmlPath, const std::string& outputCatalogPath, std::string* errorMessage = nullptr);
	bool MergeCatalogFromCsvFile(const std::string& catalogPath, std::string* errorMessage = nullptr);
	bool SaveToXmlFile(const std::string& outputPath, std::string* errorMessage = nullptr) const;
	bool SaveToMappingsFolder(const std::string& outputFileName, std::string* errorMessage = nullptr) const;

	void Clear();

	const std::vector<ActionBinding>& GetActions() const;
	std::vector<KeybindableFunction> GetComprehensiveFunctionList() const;
	const std::vector<std::string>& GetLoadedXmlFiles() const;

	std::vector<std::string> GetActionMaps() const;

	std::vector<const ActionBinding*> FindActions(
		const std::string& searchText,
		const std::optional<std::string>& actionMapFilter = std::nullopt) const;

	bool SetBinding(
		const std::string& actionMap,
		const std::string& actionName,
		std::size_t bindingSlot,
		const std::string& inputId,
		std::string* errorMessage = nullptr);

	bool AddBinding(
		const std::string& actionMap,
		const std::string& actionName,
		const std::string& inputId,
		std::string* errorMessage = nullptr);

	bool RemoveBinding(
		const std::string& actionMap,
		const std::string& actionName,
		std::size_t bindingSlot,
		std::string* errorMessage = nullptr);

	static Binding MakeBindingFromInputId(const std::string& inputId);
	static std::string ToDisplayName(const std::string& inputId);

private:
	std::vector<ActionBinding> actions_;
	std::vector<std::string> loadedXmlFiles_;
	std::string mappingsFolder_;

	ActionBinding* FindActionMutable(const std::string& actionMap, const std::string& actionName);
	const ActionBinding* FindAction(const std::string& actionMap, const std::string& actionName) const;
};

// Optional text UI to test the model without needing a GUI framework yet.
void RunSimpleCliEditor(KeybindProfile& profile);

}  // namespace sc_keybinds
