#include "Keybind_Functions.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace sc_keybinds {

namespace {

std::string ReadAllText(const std::string& path, std::string* errorMessage) {
	std::ifstream input(path, std::ios::in | std::ios::binary);
	if (!input) {
		if (errorMessage != nullptr) {
			*errorMessage = "Could not open file: " + path;
		}
		return {};
	}

	std::ostringstream buffer;
	buffer << input.rdbuf();
	return buffer.str();
}

bool WriteAllText(const std::string& path, const std::string& text, std::string* errorMessage) {
	std::filesystem::path outPath(path);
	const std::filesystem::path parent = outPath.parent_path();
	if (!parent.empty()) {
		std::error_code mkdirError;
		std::filesystem::create_directories(parent, mkdirError);
		if (mkdirError) {
			if (errorMessage != nullptr) {
				*errorMessage = "Could not create output directory: " + parent.string();
			}
			return false;
		}
	}

	std::ofstream output(path, std::ios::out | std::ios::binary | std::ios::trunc);
	if (!output) {
		if (errorMessage != nullptr) {
			*errorMessage = "Could not write file: " + path;
		}
		return false;
	}

	output << text;
	if (!output.good()) {
		if (errorMessage != nullptr) {
			*errorMessage = "Write failed for file: " + path;
		}
		return false;
	}

	return true;
}

std::string ToLower(std::string value) {
	std::transform(
		value.begin(),
		value.end(),
		value.begin(),
		[](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});
	return value;
}

std::string Trim(const std::string& value) {
	std::size_t begin = 0;
	while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
		++begin;
	}

	std::size_t end = value.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
		--end;
	}

	return value.substr(begin, end - begin);
}

std::string EscapeXml(const std::string& input) {
	std::string out;
	out.reserve(input.size() + 16);

	for (const char ch : input) {
		switch (ch) {
			case '&':
				out += "&amp;";
				break;
			case '<':
				out += "&lt;";
				break;
			case '>':
				out += "&gt;";
				break;
			case '"':
				out += "&quot;";
				break;
			case '\'':
				out += "&apos;";
				break;
			default:
				out.push_back(ch);
				break;
		}
	}

	return out;
}

std::string UnescapeXml(const std::string& input) {
	std::string out = input;

	auto replace_all = [&out](const std::string& from, const std::string& to) {
		std::size_t pos = 0;
		while ((pos = out.find(from, pos)) != std::string::npos) {
			out.replace(pos, from.size(), to);
			pos += to.size();
		}
	};

	replace_all("&quot;", "\"");
	replace_all("&apos;", "'");
	replace_all("&gt;", ">");
	replace_all("&lt;", "<");
	replace_all("&amp;", "&");

	return out;
}

std::string GetXmlAttribute(const std::string& tagBody, const std::string& attributeName) {
	const std::regex attributePattern(attributeName + "\\s*=\\s*\"([^\"]*)\"", std::regex::icase);
	std::smatch match;
	if (!std::regex_search(tagBody, match, attributePattern) || match.size() < 2) {
		return {};
	}

	return UnescapeXml(match[1].str());
}

DeviceType InferDeviceType(const std::string& inputId) {
	const std::string normalized = ToLower(inputId);
	if (normalized.rfind("kb", 0) == 0 || normalized.rfind("keyboard", 0) == 0) {
		return DeviceType::Keyboard;
	}

	if (normalized.rfind("mouse", 0) == 0 || normalized.rfind("ms", 0) == 0) {
		return DeviceType::Mouse;
	}

	if (normalized.rfind("gp", 0) == 0 || normalized.rfind("pad", 0) == 0 || normalized.rfind("joy", 0) == 0) {
		return DeviceType::Gamepad;
	}

	return DeviceType::Unknown;
}

std::string HumanizeInputId(const std::string& inputId) {
	if (inputId.empty()) {
		return "Unbound";
	}

	std::string tokenized = inputId;
	std::replace(tokenized.begin(), tokenized.end(), '_', ' ');
	std::replace(tokenized.begin(), tokenized.end(), '-', ' ');

	const std::string lowered = ToLower(tokenized);
	if (lowered == "mouse1") {
		return "Mouse Left";
	}

	if (lowered == "mouse2") {
		return "Mouse Right";
	}

	if (lowered == "mouse3") {
		return "Mouse Middle";
	}

	std::string readable;
	readable.reserve(tokenized.size());
	bool upperNext = true;
	for (const char c : tokenized) {
		if (std::isspace(static_cast<unsigned char>(c)) != 0) {
			readable.push_back(' ');
			upperNext = true;
			continue;
		}

		if (upperNext) {
			readable.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
			upperNext = false;
		} else {
			readable.push_back(c);
		}
	}

	return Trim(readable);
}

bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle) {
	if (needle.empty()) {
		return true;
	}

	const std::string haystackLower = ToLower(haystack);
	const std::string needleLower = ToLower(needle);
	return haystackLower.find(needleLower) != std::string::npos;
}

std::vector<std::string> ExpandSearchTerms(const std::string& searchText) {
	std::vector<std::string> terms;
	const std::string normalized = ToLower(Trim(searchText));
	if (normalized.empty()) {
		return terms;
	}

	auto add_term = [&terms](const std::string& value) {
		if (value.empty()) {
			return;
		}
		if (std::find(terms.begin(), terms.end(), value) == terms.end()) {
			terms.push_back(value);
		}
	};

	add_term(normalized);

	const std::vector<std::pair<std::string, std::vector<std::string>>> synonymTable = {
		{"wheels down", {"landing gear", "gear", "gear toggle"}},
		{"wheels up", {"landing gear", "gear", "gear toggle"}},
		{"gear down", {"landing gear", "gear", "gear toggle"}},
		{"gear up", {"landing gear", "gear", "gear toggle"}},
		{"landing request", {"air traffic control", "landing", "request landing"}},
		{"autopilot", {"cruise control", "autoland"}},
		{"brake", {"space brake", "ground vehicle brake"}},
		{"headlights", {"toggle exterior lights", "flashlight", "lights"}},
		{"ads", {"aim down sights", "secondary attack"}},
		{"med pen", {"medpen", "heal self", "medical"}},
	};

	for (const auto& entry : synonymTable) {
		if (normalized.find(entry.first) != std::string::npos) {
			for (const std::string& synonym : entry.second) {
				add_term(synonym);
			}
		}
	}

	std::istringstream tokenStream(normalized);
	std::string token;
	while (tokenStream >> token) {
		add_term(token);
	}

	return terms;
}

std::string DeviceTypeToString(DeviceType type) {
	switch (type) {
		case DeviceType::Keyboard:
			return "Keyboard";
		case DeviceType::Mouse:
			return "Mouse";
		case DeviceType::Gamepad:
			return "Gamepad";
		default:
			return "Unknown";
	}
}

bool EndsWithXmlExtension(const std::filesystem::path& path) {
	std::string ext = ToLower(path.extension().string());
	return ext == ".xml";
}

std::vector<std::string> ParseCsvLine(const std::string& line) {
	std::vector<std::string> fields;
	std::string current;
	bool inQuotes = false;

	for (std::size_t i = 0; i < line.size(); ++i) {
		const char ch = line[i];
		if (ch == '"') {
			if (inQuotes && i + 1 < line.size() && line[i + 1] == '"') {
				current.push_back('"');
				++i;
			} else {
				inQuotes = !inQuotes;
			}
			continue;
		}

		if (ch == ',' && !inQuotes) {
			fields.push_back(Trim(current));
			current.clear();
			continue;
		}

		current.push_back(ch);
	}

	fields.push_back(Trim(current));
	return fields;
}

bool ParseXmlToActions(
	const std::string& xml,
	const std::string& sourceFile,
	std::vector<ActionBinding>* parsedActions,
	std::string* errorMessage) {
	const std::regex actionMapBlockPattern(
		R"(<actionmap\b([^>]*)>([\s\S]*?)</\s*actionmap\s*>)",
		std::regex::icase);
	const std::regex actionPattern(
		R"(<action\b([^>]*)>([\s\S]*?)</\s*action\s*>)",
		std::regex::icase);
	const std::regex rebindPattern(
		R"(<rebind\b([^>]*)/?>)",
		std::regex::icase);

	bool foundAction = false;

	for (std::sregex_iterator mapIt(xml.begin(), xml.end(), actionMapBlockPattern), mapEnd;
		 mapIt != mapEnd;
		 ++mapIt) {
		const std::string mapAttributes = (*mapIt)[1].str();
		const std::string mapName = GetXmlAttribute(mapAttributes, "name");
		const std::string mapBody = (*mapIt)[2].str();

		for (std::sregex_iterator actionIt(mapBody.begin(), mapBody.end(), actionPattern), actionEnd;
			 actionIt != actionEnd;
			 ++actionIt) {
			const std::string actionAttributes = (*actionIt)[1].str();
			const std::string actionBody = (*actionIt)[2].str();
			const std::string actionName = GetXmlAttribute(actionAttributes, "name");

			if (actionName.empty()) {
				continue;
			}

			ActionBinding action;
			action.actionMap = mapName.empty() ? "default" : mapName;
			action.actionName = actionName;
			action.sourceFiles.push_back(sourceFile);

			for (std::sregex_iterator bindIt(actionBody.begin(), actionBody.end(), rebindPattern), bindEnd;
				 bindIt != bindEnd;
				 ++bindIt) {
				std::string inputId = GetXmlAttribute((*bindIt)[1].str(), "input");
				if (inputId.empty()) {
					inputId = GetXmlAttribute((*bindIt)[1].str(), "inputID");
				}

				if (inputId.empty()) {
					continue;
				}

				action.bindings.push_back(KeybindProfile::MakeBindingFromInputId(inputId));
			}

			parsedActions->push_back(std::move(action));
			foundAction = true;
		}
	}

	if (!foundAction) {
		if (errorMessage != nullptr) {
			*errorMessage = "No action mappings were found in XML.";
		}
		return false;
	}

	return true;
}

void MergeActionInto(std::vector<ActionBinding>* target, ActionBinding sourceAction) {
	auto it = std::find_if(
		target->begin(),
		target->end(),
		[&sourceAction](const ActionBinding& action) {
			return action.actionMap == sourceAction.actionMap && action.actionName == sourceAction.actionName;
		});

	if (it == target->end()) {
		target->push_back(std::move(sourceAction));
		return;
	}

	if (it->actionSubType.empty() && !sourceAction.actionSubType.empty()) {
		it->actionSubType = sourceAction.actionSubType;
	}

	for (const Binding& binding : sourceAction.bindings) {
		const bool exists = std::any_of(
			it->bindings.begin(),
			it->bindings.end(),
			[&binding](const Binding& existing) {
				return existing.inputId == binding.inputId;
			});
		if (!exists) {
			it->bindings.push_back(binding);
		}
	}

	for (const std::string& sourceFile : sourceAction.sourceFiles) {
		if (std::find(it->sourceFiles.begin(), it->sourceFiles.end(), sourceFile) == it->sourceFiles.end()) {
			it->sourceFiles.push_back(sourceFile);
		}
	}
}

}  // namespace

bool LoadLocalSettings(
	const std::string& settingsPath,
	LocalSettings* settings,
	std::string* errorMessage) {
	if (settings == nullptr) {
		if (errorMessage != nullptr) {
			*errorMessage = "Settings output pointer cannot be null.";
		}
		return false;
	}

	settings->mappingsFolder.clear();
	settings->masterCatalogPath.clear();
	settings->backupXmlFiles.clear();
	settings->comparisonXmlFiles.clear();
	settings->catalogCsvFiles.clear();

	std::ifstream input(settingsPath);
	if (!input) {
		if (errorMessage != nullptr) {
			*errorMessage = "Could not open settings file: " + settingsPath;
		}
		return false;
	}

	std::string line;
	while (std::getline(input, line)) {
		line = Trim(line);
		if (line.empty() || line[0] == '#') {
			continue;
		}

		const std::size_t equalsPos = line.find('=');
		if (equalsPos == std::string::npos) {
			continue;
		}

		const std::string key = ToLower(Trim(line.substr(0, equalsPos)));
		const std::string value = Trim(line.substr(equalsPos + 1));

		if (key == "mappings_folder") {
			settings->mappingsFolder = value;
			continue;
		}

		if (key == "master_catalog") {
			settings->masterCatalogPath = value;
			continue;
		}

		if (key == "backup_xml") {
			settings->backupXmlFiles.push_back(value);
			continue;
		}

		if (key == "comparison_xml") {
			settings->comparisonXmlFiles.push_back(value);
			continue;
		}

		if (key == "catalog_csv") {
			settings->catalogCsvFiles.push_back(value);
			continue;
		}
	}

	if (settings->mappingsFolder.empty()) {
		settings->mappingsFolder = KeybindProfile::DefaultMappingsFolder();
	}

	return true;
}

bool SaveLocalSettings(
	const std::string& settingsPath,
	const LocalSettings& settings,
	std::string* errorMessage) {
	std::ostringstream out;
	out << "# Star Citizen keybind tool settings\n";
	out << "mappings_folder=" << settings.mappingsFolder << "\n";

	if (!settings.masterCatalogPath.empty()) {
		out << "master_catalog=" << settings.masterCatalogPath << "\n";
	}

	for (const std::string& backupFile : settings.backupXmlFiles) {
		out << "backup_xml=" << backupFile << "\n";
	}

	for (const std::string& comparisonFile : settings.comparisonXmlFiles) {
		out << "comparison_xml=" << comparisonFile << "\n";
	}

	for (const std::string& catalogFile : settings.catalogCsvFiles) {
		out << "catalog_csv=" << catalogFile << "\n";
	}

	return WriteAllText(settingsPath, out.str(), errorMessage);
}

const char* KeybindProfile::DefaultMappingsFolder() {
	return "C:\\Program Files\\Roberts Space Industries\\StarCitizen\\LIVE\\user\\client\\0\\controls\\mappings";
}

void KeybindProfile::SetMappingsFolder(const std::string& mappingsFolder) {
	mappingsFolder_ = mappingsFolder;
}

const std::string& KeybindProfile::GetMappingsFolder() const {
	return mappingsFolder_;
}

bool KeybindProfile::LoadFromXmlFile(const std::string& profilePath, std::string* errorMessage) {
	Clear();
	loadedXmlFiles_.clear();

	const std::string xml = ReadAllText(profilePath, errorMessage);
	if (xml.empty()) {
		if (errorMessage != nullptr && errorMessage->empty()) {
			*errorMessage = "Profile file was empty or unreadable.";
		}
		return false;
	}

	std::vector<ActionBinding> parsedActions;
	if (!ParseXmlToActions(xml, profilePath, &parsedActions, errorMessage)) {
		return false;
	}

	for (ActionBinding& parsed : parsedActions) {
		MergeActionInto(&actions_, std::move(parsed));
	}

	loadedXmlFiles_.push_back(profilePath);

	const std::filesystem::path path(profilePath);
	if (path.has_parent_path()) {
		mappingsFolder_ = path.parent_path().string();
	}

	return true;
}

bool KeybindProfile::LoadFromMappingsFolder(const std::string& mappingsFolder, std::string* errorMessage) {
	// Don't clear existing actions - we want to merge user bindings with master catalog
	loadedXmlFiles_.clear();
	mappingsFolder_ = mappingsFolder;

	const std::filesystem::path folderPath(mappingsFolder);
	std::error_code existsError;
	const bool folderExists = std::filesystem::exists(folderPath, existsError);
	if (existsError || !folderExists || !std::filesystem::is_directory(folderPath)) {
		if (errorMessage != nullptr) {
			*errorMessage = "Mappings folder does not exist or is not accessible: " + mappingsFolder;
		}
		return false;
	}

	std::vector<std::filesystem::path> xmlFiles;
	for (const auto& entry : std::filesystem::directory_iterator(folderPath)) {
		if (!entry.is_regular_file()) {
			continue;
		}

		if (!EndsWithXmlExtension(entry.path())) {
			continue;
		}

		xmlFiles.push_back(entry.path());
	}

	std::sort(xmlFiles.begin(), xmlFiles.end());

	if (xmlFiles.empty()) {
		if (errorMessage != nullptr) {
			*errorMessage = "No XML files were found in folder: " + mappingsFolder;
		}
		return false;
	}

	std::vector<std::string> parseErrors;
	for (const std::filesystem::path& xmlPath : xmlFiles) {
		std::string readError;
		const std::string xml = ReadAllText(xmlPath.string(), &readError);
		if (xml.empty()) {
			parseErrors.push_back(xmlPath.filename().string() + " (read failed)");
			continue;
		}

		std::vector<ActionBinding> parsedActions;
		std::string parseError;
		if (!ParseXmlToActions(xml, xmlPath.string(), &parsedActions, &parseError)) {
			parseErrors.push_back(xmlPath.filename().string() + " (no valid actions)");
			continue;
		}

		for (ActionBinding& parsed : parsedActions) {
			MergeActionInto(&actions_, std::move(parsed));
		}
		loadedXmlFiles_.push_back(xmlPath.string());
	}

	if (actions_.empty()) {
		if (errorMessage != nullptr) {
			*errorMessage = "No key-bindable actions could be loaded from folder.";
			if (!parseErrors.empty()) {
				*errorMessage += " Failed files: ";
				for (std::size_t i = 0; i < parseErrors.size(); ++i) {
					if (i > 0) {
						*errorMessage += ", ";
					}
					*errorMessage += parseErrors[i];
				}
			}
		}
		return false;
	}

	return true;
}

bool KeybindProfile::MergeCatalogFromCsvFile(const std::string& catalogPath, std::string* errorMessage) {
	const std::string csvText = ReadAllText(catalogPath, errorMessage);
	if (csvText.empty()) {
		if (errorMessage != nullptr && errorMessage->empty()) {
			*errorMessage = "Catalog CSV was empty or unreadable: " + catalogPath;
		}
		return false;
	}

	std::istringstream stream(csvText);
	std::string line;
	std::size_t lineNumber = 0;
	std::size_t addedRows = 0;

	while (std::getline(stream, line)) {
		++lineNumber;
		line = Trim(line);
		if (line.empty()) {
			continue;
		}

		if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF
			&& static_cast<unsigned char>(line[1]) == 0xBB
			&& static_cast<unsigned char>(line[2]) == 0xBF) {
			line = line.substr(3);
		}

		const std::vector<std::string> fields = ParseCsvLine(line);
		if (fields.size() < 2) {
			continue;
		}

		if (lineNumber == 1) {
			const std::string f0 = ToLower(fields[0]);
			const std::string f1 = ToLower(fields[1]);
			if (f0 == "action map" && f1 == "function label") {
				continue;
			}
		}

		const std::string actionMap = fields[0];
		const std::string actionName = fields[1];
		const std::string actionSubType = fields.size() > 2 ? fields[2] : std::string();

		if (actionMap.empty() || actionName.empty()) {
			continue;
		}

		ActionBinding action;
		action.actionMap = actionMap;
		action.actionName = actionName;
		action.actionSubType = actionSubType;
		action.sourceFiles.push_back(catalogPath + " (catalog)");

		MergeActionInto(&actions_, std::move(action));
		++addedRows;
	}

	if (addedRows == 0) {
		if (errorMessage != nullptr) {
			*errorMessage = "No usable rows were found in catalog CSV: " + catalogPath;
		}
		return false;
	}

	return true;
}

bool KeybindProfile::LoadMasterCatalogFromXml(const std::string& catalogPath, std::string* errorMessage) {
	Clear();
	loadedXmlFiles_.clear();

	const std::string xml = ReadAllText(catalogPath, errorMessage);
	if (xml.empty()) {
		if (errorMessage != nullptr && errorMessage->empty()) {
			*errorMessage = "Master catalog XML was empty or unreadable: " + catalogPath;
		}
		return false;
	}

	std::vector<ActionBinding> parsedActions;
	if (!ParseXmlToActions(xml, catalogPath + " (master catalog)", &parsedActions, errorMessage)) {
		return false;
	}

	// Add all actions as empty templates (no bindings)
	for (ActionBinding& parsed : parsedActions) {
		parsed.bindings.clear(); // Ensure no bindings from the catalog
		MergeActionInto(&actions_, std::move(parsed));
	}

	return true;
}

bool KeybindProfile::UpdateMasterCatalogFromXml(const std::string& xmlPath, const std::string& outputCatalogPath, std::string* errorMessage) {
	const std::string xml = ReadAllText(xmlPath, errorMessage);
	if (xml.empty()) {
		if (errorMessage != nullptr && errorMessage->empty()) {
			*errorMessage = "Input XML was empty or unreadable: " + xmlPath;
		}
		return false;
	}

	std::vector<ActionBinding> parsedActions;
	if (!ParseXmlToActions(xml, xmlPath, &parsedActions, errorMessage)) {
		return false;
	}

	// Build XML with all actions but no bindings
	std::ostringstream output;
	output << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	output << "<!-- Master Catalog - Generated from: " << xmlPath << " -->\n";
	output << "<ActionMaps version=\"1\">\n";

	// Group by actionMap
	std::map<std::string, std::vector<ActionBinding>> grouped;
	for (const ActionBinding& action : parsedActions) {
		grouped[action.actionMap].push_back(action);
	}

	for (const auto& mapPair : grouped) {
		const std::string& mapName = mapPair.first;
		const std::vector<ActionBinding>& actions = mapPair.second;

		output << "  <actionmap name=\"" << EscapeXml(mapName) << "\">\n";
		for (const ActionBinding& action : actions) {
			output << "    <action name=\"" << EscapeXml(action.actionName) << "\"";
			if (!action.actionSubType.empty()) {
				output << " type=\"" << EscapeXml(action.actionSubType) << "\"";
			}
			output << ">\n";
			output << "      <!-- No bindings in master catalog -->\n";
			output << "    </action>\n";
		}
		output << "  </actionmap>\n";
	}

	output << "</ActionMaps>\n";

	return WriteAllText(outputCatalogPath, output.str(), errorMessage);
}

bool KeybindProfile::SaveToXmlFile(const std::string& outputPath, std::string* errorMessage) const {
	std::ostringstream xml;
	xml << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
	xml << "<profile>\n";

	std::vector<std::string> mapOrder;
	mapOrder.reserve(actions_.size());
	std::set<std::string> seen;
	for (const ActionBinding& action : actions_) {
		if (seen.insert(action.actionMap).second) {
			mapOrder.push_back(action.actionMap);
		}
	}

	for (const std::string& map : mapOrder) {
		xml << "  <actionmap name=\"" << EscapeXml(map) << "\">\n";

		for (const ActionBinding& action : actions_) {
			if (action.actionMap != map) {
				continue;
			}

			xml << "    <action name=\"" << EscapeXml(action.actionName) << "\">\n";
			for (const Binding& binding : action.bindings) {
				xml << "      <rebind input=\"" << EscapeXml(binding.inputId) << "\"/>\n";
			}
			xml << "    </action>\n";
		}

		xml << "  </actionmap>\n";
	}

	xml << "</profile>\n";
	return WriteAllText(outputPath, xml.str(), errorMessage);
}

bool KeybindProfile::SaveToMappingsFolder(const std::string& outputFileName, std::string* errorMessage) const {
	if (mappingsFolder_.empty()) {
		if (errorMessage != nullptr) {
			*errorMessage = "Mappings folder is not set. Load a folder or call SetMappingsFolder first.";
		}
		return false;
	}

	if (outputFileName.empty()) {
		if (errorMessage != nullptr) {
			*errorMessage = "Output file name cannot be empty.";
		}
		return false;
	}

	const std::filesystem::path outputPath = std::filesystem::path(mappingsFolder_) / outputFileName;
	return SaveToXmlFile(outputPath.string(), errorMessage);
}

void KeybindProfile::Clear() {
	actions_.clear();
}

const std::vector<ActionBinding>& KeybindProfile::GetActions() const {
	return actions_;
}

std::vector<KeybindableFunction> KeybindProfile::GetComprehensiveFunctionList() const {
	std::vector<KeybindableFunction> functions;
	functions.reserve(actions_.size());

	for (const ActionBinding& action : actions_) {
		KeybindableFunction function;
		function.actionMap = action.actionMap;
		function.actionName = action.actionName;
		function.actionSubType = action.actionSubType;
		function.bindingCount = action.bindings.size();
		function.sourceFiles = action.sourceFiles;
		functions.push_back(std::move(function));
	}

	std::sort(
		functions.begin(),
		functions.end(),
		[](const KeybindableFunction& left, const KeybindableFunction& right) {
			if (left.actionMap != right.actionMap) {
				return left.actionMap < right.actionMap;
			}
			if (left.actionSubType != right.actionSubType) {
				return left.actionSubType < right.actionSubType;
			}
			return left.actionName < right.actionName;
		});

	return functions;
}

const std::vector<std::string>& KeybindProfile::GetLoadedXmlFiles() const {
	return loadedXmlFiles_;
}

std::vector<std::string> KeybindProfile::GetActionMaps() const {
	std::vector<std::string> maps;
	maps.reserve(actions_.size());

	std::set<std::string> seen;
	for (const ActionBinding& action : actions_) {
		if (seen.insert(action.actionMap).second) {
			maps.push_back(action.actionMap);
		}
	}

	return maps;
}

std::vector<const ActionBinding*> KeybindProfile::FindActions(
	const std::string& searchText,
	const std::optional<std::string>& actionMapFilter) const {
	std::vector<const ActionBinding*> result;
	const std::vector<std::string> terms = ExpandSearchTerms(searchText);

	for (const ActionBinding& action : actions_) {
		if (actionMapFilter.has_value() && *actionMapFilter != action.actionMap) {
			continue;
		}

		bool matches = terms.empty();
		for (const std::string& term : terms) {
			if (ContainsCaseInsensitive(action.actionName, term)
				|| ContainsCaseInsensitive(action.actionMap, term)
				|| ContainsCaseInsensitive(action.actionSubType, term)) {
				matches = true;
				break;
			}
		}

		if (!matches) {
			for (const Binding& binding : action.bindings) {
				for (const std::string& term : terms) {
					if (ContainsCaseInsensitive(binding.inputId, term)
						|| ContainsCaseInsensitive(binding.displayName, term)) {
						matches = true;
						break;
					}
				}
				if (matches) {
					break;
				}
			}
		}

		if (matches) {
			result.push_back(&action);
		}
	}

	return result;
}

bool KeybindProfile::SetBinding(
	const std::string& actionMap,
	const std::string& actionName,
	std::size_t bindingSlot,
	const std::string& inputId,
	std::string* errorMessage) {
	ActionBinding* action = FindActionMutable(actionMap, actionName);
	if (action == nullptr) {
		if (errorMessage != nullptr) {
			*errorMessage = "Action not found: " + actionMap + " / " + actionName;
		}
		return false;
	}

	if (bindingSlot >= action->bindings.size()) {
		if (errorMessage != nullptr) {
			*errorMessage = "Binding slot out of range for action: " + actionName;
		}
		return false;
	}

	action->bindings[bindingSlot] = MakeBindingFromInputId(inputId);
	return true;
}

bool KeybindProfile::AddBinding(
	const std::string& actionMap,
	const std::string& actionName,
	const std::string& inputId,
	std::string* errorMessage) {
	ActionBinding* action = FindActionMutable(actionMap, actionName);
	if (action == nullptr) {
		// Action doesn't exist, create it
		ActionBinding newAction;
		newAction.actionMap = actionMap;
		newAction.actionName = actionName;
		newAction.bindings.push_back(MakeBindingFromInputId(inputId));
		actions_.push_back(newAction);
		return true;
	}

	action->bindings.push_back(MakeBindingFromInputId(inputId));
	return true;
}

bool KeybindProfile::RemoveBinding(
	const std::string& actionMap,
	const std::string& actionName,
	std::size_t bindingSlot,
	std::string* errorMessage) {
	ActionBinding* action = FindActionMutable(actionMap, actionName);
	if (action == nullptr) {
		if (errorMessage != nullptr) {
			*errorMessage = "Action not found: " + actionMap + " / " + actionName;
		}
		return false;
	}

	if (bindingSlot >= action->bindings.size()) {
		if (errorMessage != nullptr) {
			*errorMessage = "Binding slot out of range for action: " + actionName;
		}
		return false;
	}

	action->bindings.erase(action->bindings.begin() + static_cast<std::ptrdiff_t>(bindingSlot));
	return true;
}

Binding KeybindProfile::MakeBindingFromInputId(const std::string& inputId) {
	Binding binding;
	binding.inputId = inputId;
	binding.displayName = ToDisplayName(inputId);
	binding.device = InferDeviceType(inputId);
	return binding;
}

std::string KeybindProfile::ToDisplayName(const std::string& inputId) {
	return HumanizeInputId(inputId);
}

ActionBinding* KeybindProfile::FindActionMutable(const std::string& actionMap, const std::string& actionName) {
	auto it = std::find_if(
		actions_.begin(),
		actions_.end(),
		[&actionMap, &actionName](const ActionBinding& action) {
			return action.actionMap == actionMap && action.actionName == actionName;
		});

	if (it == actions_.end()) {
		return nullptr;
	}

	return &(*it);
}

const ActionBinding* KeybindProfile::FindAction(const std::string& actionMap, const std::string& actionName) const {
	auto it = std::find_if(
		actions_.begin(),
		actions_.end(),
		[&actionMap, &actionName](const ActionBinding& action) {
			return action.actionMap == actionMap && action.actionName == actionName;
		});

	if (it == actions_.end()) {
		return nullptr;
	}

	return &(*it);
}

void RunSimpleCliEditor(KeybindProfile& profile) {
	std::cout << "Star Citizen Keybind Editor (CLI mode)\n";
	std::cout << "Commands:\n";
	std::cout << "  loadfolder <path>\n";
	std::cout << "  listfiles\n";
	std::cout << "  functions\n";
	std::cout << "  list\n";
	std::cout << "  search <text>\n";
	std::cout << "  set <map> <action> <slot> <input>\n";
	std::cout << "  savefolder <filename.xml>\n";
	std::cout << "  save <path>\n";
	std::cout << "  quit\n\n";

	std::string line;
	while (true) {
		std::cout << "> ";
		if (!std::getline(std::cin, line)) {
			break;
		}

		std::istringstream stream(line);
		std::string command;
		stream >> command;
		command = ToLower(command);

		if (command == "quit" || command == "exit") {
			break;
		}

		if (command == "loadfolder") {
			std::string path;
			std::getline(stream, path);
			path = Trim(path);
			if (path.empty()) {
				path = KeybindProfile::DefaultMappingsFolder();
			}

			std::string error;
			if (!profile.LoadFromMappingsFolder(path, &error)) {
				std::cout << "Error: " << error << "\n";
			} else {
				std::cout << "Loaded folder: " << path << "\n";
				std::cout << "Actions: " << profile.GetActions().size() << "\n";
			}
			continue;
		}

		if (command == "listfiles") {
			const std::vector<std::string>& files = profile.GetLoadedXmlFiles();
			for (const std::string& file : files) {
				std::cout << "- " << file << "\n";
			}
			std::cout << "Total files: " << files.size() << "\n";
			continue;
		}

		if (command == "functions") {
			const std::vector<KeybindableFunction> functions = profile.GetComprehensiveFunctionList();
			for (const KeybindableFunction& function : functions) {
				std::cout << "- [" << function.actionMap << "] " << function.actionName
						  << " (binds: " << function.bindingCount
						  << ", xmls: " << function.sourceFiles.size() << ")\n";
			}
			std::cout << "Total functions: " << functions.size() << "\n";
			continue;
		}

		if (command == "list") {
			const std::vector<ActionBinding>& actions = profile.GetActions();
			for (std::size_t i = 0; i < actions.size(); ++i) {
				const ActionBinding& action = actions[i];
				std::cout << i + 1 << ". [" << action.actionMap << "] " << action.actionName;
				if (action.bindings.empty()) {
					std::cout << " -> <unbound>";
				} else {
					std::cout << " -> ";
					for (std::size_t b = 0; b < action.bindings.size(); ++b) {
						if (b > 0) {
							std::cout << ", ";
						}
						std::cout << b << ": " << action.bindings[b].displayName
								  << " (" << DeviceTypeToString(action.bindings[b].device) << ")";
					}
				}
				std::cout << "\n";
			}
			continue;
		}

		if (command == "search") {
			std::string text;
			std::getline(stream, text);
			text = Trim(text);
			const auto results = profile.FindActions(text);
			std::cout << "Found " << results.size() << " actions\n";
			for (const ActionBinding* action : results) {
				std::cout << "- [" << action->actionMap << "] " << action->actionName << "\n";
			}
			continue;
		}

		if (command == "set") {
			std::string map;
			std::string actionName;
			std::size_t slot = 0;
			std::string inputId;
			stream >> map >> actionName >> slot >> inputId;

			if (map.empty() || actionName.empty() || inputId.empty()) {
				std::cout << "Usage: set <map> <action> <slot> <input>\n";
				continue;
			}

			std::string error;
			if (!profile.SetBinding(map, actionName, slot, inputId, &error)) {
				std::cout << "Error: " << error << "\n";
			} else {
				std::cout << "Updated " << actionName << " slot " << slot << " -> " << inputId << "\n";
			}
			continue;
		}

		if (command == "savefolder") {
			std::string fileName;
			stream >> fileName;
			if (fileName.empty()) {
				std::cout << "Usage: savefolder <filename.xml>\n";
				continue;
			}

			std::string error;
			if (!profile.SaveToMappingsFolder(fileName, &error)) {
				std::cout << "Error: " << error << "\n";
			} else {
				std::cout << "Saved to mappings folder as: " << fileName << "\n";
			}
			continue;
		}

		if (command == "save") {
			std::string path;
			stream >> path;
			if (path.empty()) {
				std::cout << "Usage: save <path>\n";
				continue;
			}

			std::string error;
			if (!profile.SaveToXmlFile(path, &error)) {
				std::cout << "Error: " << error << "\n";
			} else {
				std::cout << "Saved: " << path << "\n";
			}
			continue;
		}

		if (!command.empty()) {
			std::cout << "Unknown command: " << command << "\n";
		}
	}
}

}  // namespace sc_keybinds
