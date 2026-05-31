# Generate comprehensive master catalog from extracted SC action names
param(
	[Parameter(Mandatory=$false)]
	[string]$ActionListFile = "sc_actions_from_exe.txt",

	[Parameter(Mandatory=$false)]
	[string]$ReferenceXmlFile = "C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_InputControl_exported.xml",

	[Parameter(Mandatory=$false)]
	[string]$OutputFile = "master_catalog_comprehensive.xml"
)

Write-Host "Loading extracted action list..."
$allActions = Get-Content $ActionListFile | Sort-Object -Unique

Write-Host "Loading reference XML for actionmap assignments..."
$refContent = Get-Content $ReferenceXmlFile -Raw

# Extract actionmap->action mappings from reference XML
$actionmapAssignments = @{}
$actionmapMatches = [regex]::Matches($refContent, '<actionmap name="([^"]+)">(.*?)</actionmap>', [System.Text.RegularExpressions.RegexOptions]::Singleline)
foreach ($amMatch in $actionmapMatches) {
	$amName = $amMatch.Groups[1].Value
	$amContent = $amMatch.Groups[2].Value
	$actionMatches = [regex]::Matches($amContent, '<action name="([^"]+)"')
	foreach ($aMatch in $actionMatches) {
		$actionName = $aMatch.Groups[1].Value
		$actionmapAssignments[$actionName] = $amName
	}
}

# Define actionmap to context mapping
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

	"turret_advanced" = @{ context="Turret"; context_id="turret" }
	"turret_movement" = @{ context="Turret"; context_id="turret" }
	"turret_main" = @{ context="Turret"; context_id="turret" }

	"vehicle_general" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_driver" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_operator" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_capacitor_assignment" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }

	"default" = @{ context="General"; context_id="general" }
}

# Category assignment by keyword matching
function Get-Category {
	param([string]$actionName)

	# Movement
	if ($actionName -match "(move|walk|run|sprint|crouch|prone|jump|climb|lean|strafe|pitch|yaw|roll|brake|throttle|afterburner|boost|speed|accel)") {
		return @{ category="Movement"; category_id="movement" }
	}

	# Weapons
	if ($actionName -match "(weapon|fire|shoot|aim|reload|zoom|ads|trigger|gimbal|guns|missiles?|launch|countermeasure)") {
		return @{ category="Weapons"; category_id="weapons" }
	}

	# Targeting
	if ($actionName -match "(target|lock|ping|scan|focus|cycle.*target|nearest|hostile|friendly|reticle)") {
		return @{ category="Targeting"; category_id="targeting" }
	}

	# View/Camera
	if ($actionName -match "(view|camera|look|fov|zoom|head|track|freelook|perspective)") {
		return @{ category="View"; category_id="view" }
	}

	# Interaction
	if ($actionName -match "(interact|use|pickup|drop|throw|open|close|activate|press|hold|toggle.*door|airlock|ramp)") {
		return @{ category="Interaction"; category_id="interaction" }
	}

	# Vehicles/Flight
	if ($actionName -match "(landing|gear|door|ramp|light|vtol|coupled|decoupled|cruise|quantum|jump|hangar|autoland|dock)") {
		return @{ category="Flight"; category_id="flight" }
	}

	# Ship Systems
	if ($actionName -match "(power|shield|capacitor|cooler|reactor|distributor|assignment|sys_)") {
		return @{ category="Ship Systems"; category_id="ship_systems" }
	}

	# Mining/Salvage/Utility
	if ($actionName -match "(mining|salvage|beam|laser|tractor|cargo|quantum)") {
		return @{ category="Utility"; category_id="utility" }
	}

	# HUD/UI
	if ($actionName -match "(hud|ui|menu|mobiglas|starmap|chat|comm|visor|helmet|display|toggle.*mode)") {
		return @{ category="HUD/UI"; category_id="hud_ui" }
	}

	# Seats/Turrets
	if ($actionName -match "(seat|turret|enter|exit|remote)") {
		return @{ category="Seats"; category_id="seats" }
	}

	# Emotes/Social
	if ($actionName -match "(emote|gesture|wave|salute|point)") {
		return @{ category="Social"; category_id="social" }
	}

	# Debug/System
	if ($actionName -match "(debug|console|dev|test|admin)") {
		return @{ category="Debug"; category_id="debug" }
	}

	# Default
	return @{ category="Other"; category_id="other" }
}

# Convert action name to human-readable description
function Get-ActionDescription {
	param([string]$actionName)

	# Remove v_ prefix
	$clean = $actionName -replace '^v_', ''

	# Convert underscores to spaces and title case
	$words = $clean -split '_'
	$titled = $words | ForEach-Object { 
		if ($_.Length -gt 0) {
			$_.Substring(0,1).ToUpper() + $_.Substring(1).ToLower()
		}
	}

	return ($titled -join ' ')
}

# Build catalog
Write-Host "Generating comprehensive catalog..."
$catalogEntries = @()
$stableId = 1

foreach ($action in $allActions) {
	# Determine actionmap from reference XML or heuristics
	$actionmap = $actionmapAssignments[$action]
	if (-not $actionmap) {
		# Heuristic assignment based on action name prefix
		if ($action -match "^v_(player|walk|run|crouch|prone|jump|lean|sprint|ads|emote)") {
			$actionmap = "player"
		}
		elseif ($action -match "^v_(move|pitch|yaw|roll|throttle|brake|coupled|vtol|afterburner|boost|strafe|freelook)") {
			$actionmap = "spaceship_movement"
		}
		elseif ($action -match "^v_(attack|fire|weapon|guns|gimbal|aim)") {
			$actionmap = "spaceship_weapons"
		}
		elseif ($action -match "^v_(shield|countermeasure|noise|chaff)") {
			$actionmap = "spaceship_defensive"
		}
		elseif ($action -match "^v_(missile|launch)") {
			$actionmap = "spaceship_missiles"
		}
		elseif ($action -match "^v_(power|shield|weapon|engine)_prio") {
			$actionmap = "spaceship_power"
		}
		elseif ($action -match "^v_(mining|beam|laser|module)") {
			$actionmap = "spaceship_mining"
		}
		elseif ($action -match "^v_(salvage|disintegrate)") {
			$actionmap = "spaceship_salvage"
		}
		elseif ($action -match "^v_(scan|ping|radar)") {
			$actionmap = "spaceship_scanning"
		}
		elseif ($action -match "^v_(turret|gunner)") {
			$actionmap = "turret_movement"
		}
		elseif ($action -match "^v_(vehicle|driver|wheel)") {
			$actionmap = "vehicle_general"
		}
		elseif ($action -match "^v_(seat|enter|exit|remote_turret)") {
			$actionmap = "seat_general"
		}
		elseif ($action -match "^v_emote") {
			$actionmap = "player_emotes"
		}
		else {
			$actionmap = "spaceship_general"  # Default fallback
		}
	}

	# Get context from actionmap
	$contextInfo = $actionmapToContext[$actionmap]
	if (-not $contextInfo) {
		$contextInfo = @{ context="General"; context_id="general" }
	}

	# Get category
	$categoryInfo = Get-Category -actionName $action

	# Generate description
	$description = Get-ActionDescription -actionName $action

	# Create normalized token (same as action name for consistency)
	$normalizedToken = $action

	# Create catalog entry
	$entry = [PSCustomObject]@{
		StableId = $stableId
		NormalizedToken = $normalizedToken
		ContextId = $contextInfo.context_id
		Context = $contextInfo.context
		CategoryId = $categoryInfo.category_id
		Category = $categoryInfo.category
		ActionName = $action
		Description = $description
		Mode = "button"  # Default; would need schema analysis to detect axis modes
		Actionmap = $actionmap
	}

	$catalogEntries += $entry
	$stableId++
}

# Write XML output
Write-Host "Writing XML output..."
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

Write-Host "Generated catalog with $($catalogEntries.Count) actions"
Write-Host "Output written to: $OutputFile"

# Summary by context
Write-Host "`nActions by context:"
$catalogEntries | Group-Object Context | Sort-Object Count -Descending | ForEach-Object {
	Write-Host "  $($_.Name): $($_.Count)"
}

Write-Host "`nActions by category:"
$catalogEntries | Group-Object Category | Sort-Object Count -Descending | ForEach-Object {
	Write-Host "  $($_.Name): $($_.Count)"
}
