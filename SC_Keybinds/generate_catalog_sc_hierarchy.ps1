# Generate master catalog using Star Citizen's original display hierarchy
param(
	[Parameter(Mandatory=$false)]
	[string[]]$ReferenceXmlFiles = @(
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_Derek_exported.xml",
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_InputControl_exported.xml",
		"C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_240724_SCK3_KVT_exported.xml"
	),

	[Parameter(Mandatory=$false)]
	[string]$BinaryActionListFile = "sc_actions_from_exe.txt",

	[Parameter(Mandatory=$false)]
	[string]$OutputFile = "master_catalog_sc_hierarchy.xml"
)

Write-Host "=== GENERATING CATALOG WITH SC HIERARCHY ==="
Write-Host ""

# Star Citizen's display hierarchy mapping
# Maps actionmap -> { context, category }
$scHierarchy = @{
	# Vehicles
	"spaceship_defensive"       = @{ context = "Ship"; category = "Shields and Countermeasures" }
	"spaceship_power"           = @{ context = "Ship"; category = "Power" }
	"spaceship_hud"             = @{ context = "Ship"; category = "HUD" }
	"lights"                    = @{ context = "Ship"; category = "Lights" }
	"mobiglas"                  = @{ context = "Ship"; category = "Mobiglas" }
	"stopwatch"                 = @{ context = "Ship"; category = "Stop Watch" }

	# Vehicles - Seats and Operator Modes
	"seat_general"              = @{ context = "Ship"; category = "Seats and Operator Modes" }
	"seat_operator"             = @{ context = "Ship"; category = "Seats and Operator Modes" }

	# Vehicles - Cockpit
	"spaceship_general"         = @{ context = "Ship"; category = "Cockpit" }
	"vehicle_general"           = @{ context = "Ground Vehicle"; category = "General" }

	# Vehicles - MFD
	"spaceship_mfd"             = @{ context = "Ship"; category = "Multi Function Displays (MFD)" }

	# Vehicles - View
	"spaceship_view"            = @{ context = "Ship"; category = "View" }
	"vehicle_view"              = @{ context = "Ground Vehicle"; category = "View" }

	# Flight - Movement
	"spaceship_movement"        = @{ context = "Ship"; category = "Movement" }
	"flight_movement"           = @{ context = "Ship"; category = "Movement" }

	# Flight - Quantum Travel
	"spaceship_quantum"         = @{ context = "Ship"; category = "Quantum Travel" }

	# Flight - Docking
	"spaceship_docking"         = @{ context = "Ship"; category = "Docking" }

	# Vehicles - Targeting
	"spaceship_targeting"       = @{ context = "Ship"; category = "Targeting" }
	"vehicle_targeting"         = @{ context = "Ground Vehicle"; category = "Targeting" }

	# Vehicles - Target Cycling
	"spaceship_target_cycling"  = @{ context = "Ship"; category = "Target Cycling" }

	# Flight - Target Hailing
	"spaceship_hailing"         = @{ context = "Ship"; category = "Target Hailing" }

	# Flight - Radar
	"spaceship_radar"           = @{ context = "Ship"; category = "Radar" }

	# Vehicles - Scanning
	"spaceship_scanning"        = @{ context = "Ship"; category = "Scanning" }
	"vehicle_scanning"          = @{ context = "Ground Vehicle"; category = "Scanning" }

	# Vehicles - Mining
	"spaceship_mining"          = @{ context = "Ship"; category = "Mining" }
	"vehicle_mining"            = @{ context = "Ground Vehicle"; category = "Mining" }

	# Vehicles - Salvage
	"spaceship_salvage"         = @{ context = "Ship"; category = "Salvage" }

	# Turret
	"turret_movement"           = @{ context = "Turret"; category = "Movement" }
	"turret_main"               = @{ context = "Turret"; category = "Movement" }
	"turret_advanced"           = @{ context = "Turret"; category = "Advanced" }

	# Vehicles - Weapons
	"spaceship_weapons"         = @{ context = "Ship"; category = "Weapons" }
	"vehicle_weapons"           = @{ context = "Ground Vehicle"; category = "Weapons" }

	# Vehicles - Missiles
	"spaceship_missiles"        = @{ context = "Ship"; category = "Missiles" }
	"vehicle_missiles"          = @{ context = "Ground Vehicle"; category = "Missiles" }

	# Vehicles - Capacitor Assignment
	"vehicle_capacitor_assignment" = @{ context = "Ship"; category = "Power" }

	# Ground Vehicle
	"vehicle_driver"            = @{ context = "Ground Vehicle"; category = "Movement" }
	"vehicle_operator"          = @{ context = "Ground Vehicle"; category = "General" }

	# On Foot
	"player"                    = @{ context = "On Foot"; category = "All" }
	"player_input_optical_tracking" = @{ context = "On Foot"; category = "Head Tracking" }
	"player_choice"             = @{ context = "On Foot"; category = "Interaction" }

	# E.V.A
	"zero_g"                    = @{ context = "EVA"; category = "All" }
	"zero_g_traversal"          = @{ context = "EVA"; category = "Zero-G Traversal" }

	# Social
	"social"                    = @{ context = "General"; category = "Social - General" }
	"social_invites"            = @{ context = "General"; category = "Social - Invites" }
	"player_emotes"             = @{ context = "General"; category = "Social - Emotes" }

	# Camera
	"default"                   = @{ context = "Camera"; category = "Advanced Camera Controls" }
	"camera_default"            = @{ context = "Camera"; category = "Advanced Camera Controls" }
	"advanced_camera_controls"  = @{ context = "Camera"; category = "Advanced Camera Controls" }

	# Electronic Access - Spectator
	"spectator"                 = @{ context = "General"; category = "Electronic Access - Spectator" }

	# VOIP and Head Tracking
	"voip"                      = @{ context = "General"; category = "VOIP, FOIP and Head Tracking" }
	"head_tracking"             = @{ context = "General"; category = "VOIP, FOIP and Head Tracking" }
	"foip"                      = @{ context = "General"; category = "VOIP, FOIP and Head Tracking" }

	# Quick Keys / Inner Thought
	"quick_keys"                = @{ context = "General"; category = "Quick Keys and Interactions" }
	"interactions"              = @{ context = "General"; category = "Quick Keys and Interactions" }
	"inner_thought"             = @{ context = "General"; category = "Quick Keys and Interactions" }
}

# Data structure: action_name -> { actionmap, context, category, description }
$actionDatabase = @{}

# Step 1: Load all XML files and extract actions with their actionmaps
Write-Host "Step 1: Loading XML files..."
$xmlActionCount = 0
foreach ($xmlFile in $ReferenceXmlFiles) {
	if (Test-Path $xmlFile) {
		Write-Host "  Loading: $(Split-Path $xmlFile -Leaf)"
		[xml]$xml = Get-Content $xmlFile

		foreach ($actionmap in $xml.ActionMaps.actionmap) {
			$actionmapName = $actionmap.name

			foreach ($action in $actionmap.action) {
				$actionName = $action.name

				if (-not $actionDatabase.ContainsKey($actionName)) {
					$actionDatabase[$actionName] = @{
						actionmap = $actionmapName
						seenIn = @($actionmapName)
					}
					$xmlActionCount++
				} else {
					if ($actionDatabase[$actionName].seenIn -notcontains $actionmapName) {
						$actionDatabase[$actionName].seenIn += $actionmapName
					}
				}
			}
		}
	}
}

Write-Host "  Loaded $xmlActionCount unique actions from XML files"
Write-Host ""

# Step 2: Load binary-extracted actions
Write-Host "Step 2: Loading binary-extracted actions..."
$binaryActions = @()
if (Test-Path $BinaryActionListFile) {
	$binaryActions = Get-Content $BinaryActionListFile | Where-Object { $_ -match "^v_" }
	Write-Host "  Loaded $($binaryActions.Count) actions from binary"
} else {
	Write-Host "  WARNING: Binary action list not found: $BinaryActionListFile"
}
Write-Host ""

# Step 3: Merge binary actions (assign actionmap via heuristics)
Write-Host "Step 3: Merging binary actions..."
$addedFromBinary = 0
foreach ($actionName in $binaryActions) {
	if (-not $actionDatabase.ContainsKey($actionName)) {
		# Heuristic actionmap assignment for binary-only actions
		$actionmap = "spaceship_general" # default

		if ($actionName -match "turret") { $actionmap = "turret_movement" }
		elseif ($actionName -match "weapon|fire|aim") { $actionmap = "spaceship_weapons" }
		elseif ($actionName -match "missile|countermeasure") { $actionmap = "spaceship_missiles" }
		elseif ($actionName -match "quantum|jump") { $actionmap = "spaceship_quantum" }
		elseif ($actionName -match "target|lock") { $actionmap = "spaceship_targeting" }
		elseif ($actionName -match "scan") { $actionmap = "spaceship_scanning" }
		elseif ($actionName -match "mining|laser") { $actionmap = "spaceship_mining" }
		elseif ($actionName -match "salvage") { $actionmap = "spaceship_salvage" }
		elseif ($actionName -match "power|capacitor") { $actionmap = "spaceship_power" }
		elseif ($actionName -match "shield") { $actionmap = "spaceship_defensive" }
		elseif ($actionName -match "view|look|camera") { $actionmap = "spaceship_view" }
		elseif ($actionName -match "flight|pitch|roll|yaw|strafe|throttle") { $actionmap = "spaceship_movement" }
		elseif ($actionName -match "seat|eject|enter") { $actionmap = "seat_general" }
		elseif ($actionName -match "door|ramp|ladder") { $actionmap = "spaceship_general" }
		elseif ($actionName -match "emote") { $actionmap = "player_emotes" }
		elseif ($actionName -match "player|walk|run|crouch|prone") { $actionmap = "player" }
		elseif ($actionName -match "eva|zero_g") { $actionmap = "zero_g" }
		elseif ($actionName -match "vehicle") { $actionmap = "vehicle_driver" }

		$actionDatabase[$actionName] = @{
			actionmap = $actionmap
			seenIn = @("binary_extraction")
		}
		$addedFromBinary++
	}
}
Write-Host "  Added $addedFromBinary new actions from binary"
Write-Host ""

# Step 4: Assign context and category based on actionmap
Write-Host "Step 4: Assigning context and category..."
foreach ($actionName in $actionDatabase.Keys) {
	$entry = $actionDatabase[$actionName]
	$actionmap = $entry.actionmap

	# Look up in hierarchy map
	if ($scHierarchy.ContainsKey($actionmap)) {
		$entry.context = $scHierarchy[$actionmap].context
		$entry.category = $scHierarchy[$actionmap].category
	} else {
		# Fallback for unknown actionmaps
		$entry.context = "General"
		$entry.category = "Other"
		Write-Host "  WARNING: Unknown actionmap '$actionmap' for action '$actionName'"
	}

	# Generate description from action name
	$desc = $actionName -replace "^v_", "" -replace "_", " "
	$desc = (Get-Culture).TextInfo.ToTitleCase($desc.ToLower())
	$entry.description = $desc
}
Write-Host ""

# Step 5: Generate XML output
Write-Host "Step 5: Generating XML output..."
$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine('<?xml version="1.0" encoding="UTF-8"?>')
[void]$sb.AppendLine('<master_catalog>')

$stableId = 1
foreach ($actionName in ($actionDatabase.Keys | Sort-Object)) {
	$entry = $actionDatabase[$actionName]

	$contextId = $entry.context -replace " ", "_" -replace "-", "_"
	$categoryId = $entry.category -replace " ", "_" -replace "-", "_"
	$normalizedToken = $actionName -replace "^v_", ""

	# Escape XML entities in description
	$desc = $entry.description -replace "&", "&amp;" -replace '"', "&quot;" -replace "'", "&apos;" -replace "<", "&lt;" -replace ">", "&gt;"

	$line = "  <bind stable_id=""$stableId"" normalized_token=""$normalizedToken"" context_id=""$contextId"" context=""$($entry.context)"" category_id=""$categoryId"" category=""$($entry.category)"" action_name=""$actionName"" description=""$desc"" mode=""undefined"" actionmap=""$($entry.actionmap)""/>"
	[void]$sb.AppendLine($line)

	$stableId++
}

[void]$sb.AppendLine('</master_catalog>')

$sb.ToString() | Out-File -FilePath $OutputFile -Encoding UTF8

Write-Host "✓ Generated catalog: $OutputFile"
Write-Host "  Total actions: $($actionDatabase.Count)"
Write-Host ""

# Summary by context
Write-Host "Context breakdown:"
$byContext = $actionDatabase.Values | Group-Object context | Sort-Object Name
foreach ($group in $byContext) {
	Write-Host "  $($group.Name): $($group.Count) actions"
}
Write-Host ""

# Category breakdown (top 20)
Write-Host "Top 20 categories:"
$byCategory = $actionDatabase.Values | Group-Object category | Sort-Object Count -Descending | Select-Object -First 20
foreach ($group in $byCategory) {
	Write-Host "  $($group.Name): $($group.Count) actions"
}

Write-Host ""
Write-Host "=== COMPLETE ==="

