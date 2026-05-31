# Generate comprehensive master catalog by merging multiple sources
param(
	[Parameter(Mandatory=$false)]
	[string]$BinaryActionListFile = "sc_actions_from_exe.txt",

	[Parameter(Mandatory=$false)]
	[string[]]$ReferenceXmlFiles = @(
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_240724_SCK3_KVT_exported.xml",
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_InputControl_exported.xml",
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_Derek_exported.xml"
	),

	[Parameter(Mandatory=$false)]
	[string]$OutputFile = "master_catalog_merged.xml"
)

Write-Host "=== MERGING MULTIPLE SOURCES ==="
Write-Host ""

# Data structure: action_name -> { actionmap, context, category }
$actionDatabase = @{}

# Step 1: Load all XML files and extract actual actionmap->action mappings
Write-Host "Step 1: Loading XML files..."
foreach ($xmlFile in $ReferenceXmlFiles) {
	if (Test-Path $xmlFile) {
		Write-Host "  Loading: $(Split-Path $xmlFile -Leaf)"
		[xml]$xml = Get-Content $xmlFile

		foreach ($actionmap in $xml.ActionMaps.actionmap) {
			$actionmapName = $actionmap.name

			foreach ($action in $actionmap.action) {
				$actionName = $action.name

				# Store the actual actionmap this action appears in
				if (-not $actionDatabase.ContainsKey($actionName)) {
					$actionDatabase[$actionName] = @{
						actionmap = $actionmapName
						seenIn = @($actionmapName)
					}
				} else {
					# Track if action appears in multiple actionmaps
					if ($actionDatabase[$actionName].seenIn -notcontains $actionmapName) {
						$actionDatabase[$actionName].seenIn += $actionmapName
					}
				}
			}
		}
	}
}

Write-Host "  Loaded $($actionDatabase.Count) unique actions from XML files"
Write-Host ""

# Step 2: Add actions from binary that aren't in XML
Write-Host "Step 2: Adding actions from binary extraction..."
if (Test-Path $BinaryActionListFile) {
	$binaryActions = Get-Content $BinaryActionListFile
	$addedCount = 0

	foreach ($action in $binaryActions) {
		if (-not $actionDatabase.ContainsKey($action)) {
			# Assign actionmap based on heuristics
			$actionmap = "spaceship_general"  # default

			if ($action -match "^player_") { $actionmap = "player" }
			elseif ($action -match "^emote_") { $actionmap = "player_emotes" }
			elseif ($action -match "^turret_") { $actionmap = "turret_movement" }
			elseif ($action -match "^vehicle_") { $actionmap = "vehicle_general" }
			elseif ($action -match "^spaceship_movement") { $actionmap = "spaceship_movement" }
			elseif ($action -match "^spaceship_weapons") { $actionmap = "spaceship_weapons" }
			elseif ($action -match "^v_(move|pitch|yaw|roll|throttle|brake|strafe|afterburner|boost)") { $actionmap = "spaceship_movement" }
			elseif ($action -match "^v_(fire|weapon|aim|gimbal)") { $actionmap = "spaceship_weapons" }
			elseif ($action -match "^v_(shield|countermeasure)") { $actionmap = "spaceship_defensive" }
			elseif ($action -match "^v_missile") { $actionmap = "spaceship_missiles" }
			elseif ($action -match "^v_power") { $actionmap = "spaceship_power" }
			elseif ($action -match "^v_(mining|salvage|scan)") { $actionmap = "spaceship_$($matches[1])" }

			$actionDatabase[$action] = @{
				actionmap = $actionmap
				seenIn = @($actionmap)
			}
			$addedCount++
		}
	}

	Write-Host "  Added $addedCount new actions from binary"
}
Write-Host "  Total unique actions: $($actionDatabase.Count)"
Write-Host ""

# Step 3: Assign contexts and categories
Write-Host "Step 3: Assigning contexts and categories..."

$actionmapToContext = @{
	"player" = @{ context="On Foot"; context_id="on_foot" }
	"player_emotes" = @{ context="On Foot"; context_id="on_foot" }
	"player_choice" = @{ context="On Foot"; context_id="on_foot" }
	"player_input_optical_tracking" = @{ context="On Foot"; context_id="on_foot" }

	"seat_general" = @{ context="Ship"; context_id="ship" }
	"spaceship_defensive" = @{ context="Ship"; context_id="ship" }
	"spaceship_general" = @{ context="Ship"; context_id="ship" }
	"spaceship_hud" = @{ context="Ship"; context_id="ship" }
	"spaceship_missiles" = @{ context="Ship"; context_id="ship" }
	"spaceship_movement" = @{ context="Ship"; context_id="ship" }
	"spaceship_power" = @{ context="Ship"; context_id="ship" }
	"spaceship_salvage" = @{ context="Ship"; context_id="ship" }
	"spaceship_scanning" = @{ context="Ship"; context_id="ship" }
	"spaceship_weapons" = @{ context="Ship"; context_id="ship" }
	"spaceship_mining" = @{ context="Ship"; context_id="ship" }
	"spaceship_target_hailing" = @{ context="Ship"; context_id="ship" }
	"spaceship_ping" = @{ context="Ship"; context_id="ship" }
	"spaceship_radar" = @{ context="Ship"; context_id="ship" }
	"spaceship_docking" = @{ context="Ship"; context_id="ship" }
	"spaceship_view" = @{ context="Ship"; context_id="ship" }

	"turret_advanced" = @{ context="Turret"; context_id="turret" }
	"turret_movement" = @{ context="Turret"; context_id="turret" }
	"turret_main" = @{ context="Turret"; context_id="turret" }

	"vehicle_general" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_driver" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_operator" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_capacitor_assignment" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }

	"default" = @{ context="General"; context_id="general" }
}

function Get-Category {
	param([string]$actionName)

	if ($actionName -match "(move|walk|run|sprint|crouch|prone|jump|climb|lean|strafe|pitch|yaw|roll|brake|throttle|afterburner|boost|speed|accel)") {
		return @{ category="Movement"; category_id="movement" }
	}
	if ($actionName -match "(weapon|fire|shoot|aim|reload|zoom|ads|trigger|gimbal|guns|missiles?|launch|countermeasure)") {
		return @{ category="Weapons"; category_id="weapons" }
	}
	if ($actionName -match "(target|lock|ping|scan|focus|cycle.*target|nearest|hostile|friendly|reticle)") {
		return @{ category="Targeting"; category_id="targeting" }
	}
	if ($actionName -match "(view|camera|look|fov|zoom|head|track|freelook|perspective)") {
		return @{ category="View"; category_id="view" }
	}
	if ($actionName -match "(interact|use|pickup|drop|throw|open|close|activate|press|hold|toggle.*door|airlock|ramp)") {
		return @{ category="Interaction"; category_id="interaction" }
	}
	if ($actionName -match "(landing|gear|door|ramp|light|vtol|coupled|decoupled|cruise|quantum|jump|hangar|autoland|dock)") {
		return @{ category="Flight"; category_id="flight" }
	}
	if ($actionName -match "(power|shield|capacitor|cooler|reactor|distributor|assignment|sys_)") {
		return @{ category="Ship Systems"; category_id="ship_systems" }
	}
	if ($actionName -match "(mining|salvage|beam|laser|tractor|cargo|quantum)") {
		return @{ category="Utility"; category_id="utility" }
	}
	if ($actionName -match "(hud|ui|menu|mobiglas|starmap|chat|comm|visor|helmet|display|toggle.*mode)") {
		return @{ category="HUD/UI"; category_id="hud_ui" }
	}
	if ($actionName -match "(seat|turret|enter|exit|remote)") {
		return @{ category="Seats"; category_id="seats" }
	}
	if ($actionName -match "^emote_") {
		return @{ category="Social"; category_id="social" }
	}
	if ($actionName -match "(debug|console|dev|test|admin)") {
		return @{ category="Debug"; category_id="debug" }
	}

	return @{ category="Other"; category_id="other" }
}

function Get-ActionDescription {
	param([string]$actionName)

	# Remove prefixes
	$clean = $actionName -replace '^(v_|turret_|emote_|player_|spaceship_|vehicle_)', ''

	# Convert underscores to spaces and title case
	$words = $clean -split '_'
	$titled = $words | ForEach-Object { 
		if ($_.Length -gt 0) {
			$_.Substring(0,1).ToUpper() + $_.Substring(1).ToLower()
		}
	}

	return ($titled -join ' ')
}

# Build catalog entries
Write-Host "Step 4: Building catalog entries..."
$catalogEntries = @()
$stableId = 1

foreach ($actionName in ($actionDatabase.Keys | Sort-Object)) {
	$actionInfo = $actionDatabase[$actionName]
	$actionmap = $actionInfo.actionmap

	# Get context from actionmap
	$contextInfo = $actionmapToContext[$actionmap]
	if (-not $contextInfo) {
		$contextInfo = @{ context="General"; context_id="general" }
	}

	# Get category
	$categoryInfo = Get-Category -actionName $actionName

	# Generate description
	$description = Get-ActionDescription -actionName $actionName

	# Detect mode (axis vs button)
	$mode = "button"
	if ($actionName -match "_(abs|rel|mouse|x|y|z)$") {
		$mode = "axis"
	}

	# Create entry
	$entry = [PSCustomObject]@{
		StableId = $stableId
		NormalizedToken = $actionName
		ContextId = $contextInfo.context_id
		Context = $contextInfo.context
		CategoryId = $categoryInfo.category_id
		Category = $categoryInfo.category
		ActionName = $actionName
		Description = $description
		Mode = $mode
		Actionmap = $actionmap
		SeenInMaps = ($actionInfo.seenIn -join ", ")
	}

	$catalogEntries += $entry
	$stableId++
}

# Write XML output
Write-Host "Step 5: Writing XML output..."
$xmlWriter = New-Object System.Xml.XmlTextWriter($OutputFile, [System.Text.Encoding]::UTF8)
$xmlWriter.Formatting = 'Indented'
$xmlWriter.Indentation = 2

$xmlWriter.WriteStartDocument()
$xmlWriter.WriteStartElement('master_catalog')

foreach ($entry in $catalogEntries) {
	$xmlWriter.WriteStartElement('bind')
	$xmlWriter.WriteAttributeString('stable_id', $entry.StableId)
	$xmlWriter.WriteAttributeString('normalized_token', $entry.NormalizedToken)
	$xmlWriter.WriteAttributeString('context_id', $entry.ContextId)
	$xmlWriter.WriteAttributeString('context', $entry.Context)
	$xmlWriter.WriteAttributeString('category_id', $entry.CategoryId)
	$xmlWriter.WriteAttributeString('category', $entry.Category)
	$xmlWriter.WriteAttributeString('action_name', $entry.ActionName)
	$xmlWriter.WriteAttributeString('description', $entry.Description)
	$xmlWriter.WriteAttributeString('mode', $entry.Mode)
	$xmlWriter.WriteAttributeString('actionmap', $entry.Actionmap)
	$xmlWriter.WriteEndElement()
}

$xmlWriter.WriteEndElement()
$xmlWriter.WriteEndDocument()
$xmlWriter.Close()

Write-Host ""
Write-Host "=== COMPLETE ==="
Write-Host "Generated catalog with $($catalogEntries.Count) actions"
Write-Host "Output written to: $OutputFile"
Write-Host ""

# Summary by context
Write-Host "Actions by context:"
$catalogEntries | Group-Object Context | Sort-Object Count -Descending | ForEach-Object {
	Write-Host "  $($_.Name): $($_.Count)"
}

Write-Host ""
Write-Host "Actions by category:"
$catalogEntries | Group-Object Category | Sort-Object Count -Descending | ForEach-Object {
	Write-Host "  $($_.Name): $($_.Count)"
}

Write-Host ""
Write-Host "Actionmaps found:"
$catalogEntries | Group-Object Actionmap | Sort-Object Name | ForEach-Object {
	Write-Host "  $($_.Name): $($_.Count) actions"
}
