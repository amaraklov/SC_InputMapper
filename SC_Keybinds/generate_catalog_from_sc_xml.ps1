# Generate master_catalog_correlated.xml from a Star Citizen keybind export
# Usage: .\generate_catalog_from_sc_xml.ps1 -InputFile "path\to\sc_layout.xml" -OutputFile "master_catalog_correlated.xml"

param(
	[Parameter(Mandatory=$true)]
	[string]$InputFile,

	[Parameter(Mandatory=$false)]
	[string]$OutputFile = "master_catalog_generated.xml"
)

# Read the SC XML file
$content = Get-Content $InputFile -Raw

# Define actionmap to context mapping
$actionmapToContext = @{
	"player" = @{ context="On Foot"; context_id="on_foot" }
	"player_emotes" = @{ context="On Foot"; context_id="on_foot" }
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
	"turret_advanced" = @{ context="Turret"; context_id="turret" }
	"turret_movement" = @{ context="Turret"; context_id="turret" }
	"vehicle_capacitor_assignment" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
	"vehicle_general" = @{ context="Ground Vehicle"; context_id="ground_vehicle" }
}

# Function to convert action name to display name
function Convert-ActionNameToDisplay {
	param([string]$actionName)

	# Remove "v_" prefix if present
	$displayName = $actionName -replace '^v_', ''

	# Replace underscores with spaces
	$displayName = $displayName -replace '_', ' '

	# Capitalize each word
	$displayName = (Get-Culture).TextInfo.ToTitleCase($displayName)

	return $displayName
}

# Function to categorize actions
function Get-ActionCategory {
	param([string]$actionName, [string]$actionmap)

	# Define category keywords
	$categories = @{
		"movement" = @("move", "strafe", "walk", "run", "jump", "crouch", "prone", "lean", "roll", "pitch", "yaw", "throttle", "brake", "boost", "afterburner", "speed", "accel", "landing", "takeoff", "vtol", "ifcs", "esp", "lock_rotation")
		"weapons" = @("fire", "trigger", "weapon", "gun", "missile", "torpedo", "bomb", "reload", "gimbal", "aim", "lock", "cycle_weapon", "firing_mode")
		"targeting" = @("target", "lock", "pin", "cycle_hostile", "cycle_friendly", "cycle_all", "nearest", "reset_target")
		"power" = @("power", "shield", "capacitor", "cooler", "reactor", "energy", "battery")
		"interaction" = @("interact", "use", "open", "close", "door", "ramp", "seat", "enter", "exit", "eject")
		"hud" = @("hud", "view", "camera", "look", "zoom", "fov", "ui", "mfd", "display", "mode", "scan")
		"lights" = @("light", "headlight", "landing_light", "exterior_light")
		"mining" = @("mining", "laser", "extraction", "fracture", "optimal", "throttle_mining")
		"salvage" = @("salvage", "beam")
		"scanning" = @("scan", "ping", "scanner")
		"quantum" = @("quantum", "jump", "calibration")
		"turret" = @("turret", "remote_turret", "gunner")
		"emotes" = @("emote", "wave", "salute", "point")
		"vehicle" = @("vehicle", "ground")
	}

	$lowerName = $actionName.ToLower()

	foreach ($category in $categories.Keys) {
		foreach ($keyword in $categories[$category]) {
			if ($lowerName -match $keyword) {
				return (Get-Culture).TextInfo.ToTitleCase($category)
			}
		}
	}

	# Default category based on actionmap
	if ($actionmap -match "spaceship") { return "Flight" }
	if ($actionmap -match "player") { return "General" }
	if ($actionmap -match "vehicle") { return "Vehicle" }
	if ($actionmap -match "turret") { return "Turret" }

	return "General"
}

# Parse actionmaps and actions
$actionmapPattern = '<actionmap name="([^"]+)">([\s\S]*?)</actionmap>'
$actionPattern = '<action name="([^"]+)">'

$output = @()
$output += '<?xml version="1.0" encoding="UTF-8"?>'
$output += '<master_catalog version="1.0">'
$output += '  <!-- Generated from Star Citizen keybind export -->'

$actionmaps = [regex]::Matches($content, $actionmapPattern)

foreach ($actionmapMatch in $actionmaps) {
	$actionmapName = $actionmapMatch.Groups[1].Value
	$actionmapBody = $actionmapMatch.Groups[2].Value

	# Get context info
	$contextInfo = $actionmapToContext[$actionmapName]
	if (-not $contextInfo) {
		$contextInfo = @{ context="Other"; context_id="other" }
	}

	# Extract all actions in this actionmap
	$actions = [regex]::Matches($actionmapBody, $actionPattern)

	foreach ($actionMatch in $actions) {
		$actionName = $actionMatch.Groups[1].Value
		$displayName = Convert-ActionNameToDisplay $actionName
		$category = Get-ActionCategory $actionName $actionmapName

		# Generate stable_id
		$stableId = "$($contextInfo.context_id).$($category.ToLower()).$actionName"

		# Generate normalized_token (action name without v_ prefix)
		$normalizedToken = $actionName -replace '^v_', ''

		$output += "  <bind stable_id=`"$stableId`" normalized_token=`"$normalizedToken`" context_id=`"$($contextInfo.context_id)`" context=`"$($contextInfo.context)`" category_id=`"$($category.ToLower())`" category=`"$category`" action_name=`"$actionName`" description=`"$displayName`" mode=`"press`" actionmap=`"$actionmapName`">"
		$output += "    <default_binding device=`"unknown`">Not Set</default_binding>"
		$output += "  </bind>"
	}
}

$output += '</master_catalog>'

# Write output
$output | Out-File -FilePath $OutputFile -Encoding UTF8
Write-Host "Generated catalog with $(($output | Where-Object { $_ -match '<bind' }).Count) actions"
Write-Host "Output written to: $OutputFile"
