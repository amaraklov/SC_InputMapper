# Remap existing catalog categories to match Star Citizen's display hierarchy
$inputFile = "master_catalog_correlated.xml"
$outputFile = "master_catalog_sc_hierarchy.xml"

Write-Host "Remapping catalog categories to SC hierarchy..."

[xml]$catalog = Get-Content $inputFile

# SC hierarchy mapping: actionmap -> category
$scCategories = @{
	"spaceship_defensive"       = "Shields and Countermeasures"
	"spaceship_power"           = "Power"
	"spaceship_hud"             = "HUD"
	"lights"                    = "Lights"
	"mobiglas"                  = "Mobiglas"
	"stopwatch"                 = "Stop Watch"
	"seat_general"              = "Seats and Operator Modes"
	"seat_operator"             = "Seats and Operator Modes"
	"spaceship_general"         = "Cockpit"
	"vehicle_general"           = "General"
	"spaceship_mfd"             = "Multi Function Displays (MFD)"
	"spaceship_view"            = "View"
	"vehicle_view"              = "View"
	"spaceship_movement"        = "Movement"
	"flight_movement"           = "Movement"
	"spaceship_quantum"         = "Quantum Travel"
	"spaceship_docking"         = "Docking"
	"spaceship_targeting"       = "Targeting"
	"vehicle_targeting"         = "Targeting"
	"spaceship_target_cycling"  = "Target Cycling"
	"spaceship_hailing"         = "Target Hailing"
	"spaceship_radar"           = "Radar"
	"spaceship_scanning"        = "Scanning"
	"vehicle_scanning"          = "Scanning"
	"spaceship_mining"          = "Mining"
	"vehicle_mining"            = "Mining"
	"spaceship_salvage"         = "Salvage"
	"turret_movement"           = "Movement"
	"turret_main"               = "Movement"
	"turret_advanced"           = "Advanced"
	"spaceship_weapons"         = "Weapons"
	"vehicle_weapons"           = "Weapons"
	"spaceship_missiles"        = "Missiles"
	"vehicle_missiles"          = "Missiles"
	"vehicle_capacitor_assignment" = "Power"
	"vehicle_driver"            = "Movement"
	"vehicle_operator"          = "General"
	"player"                    = "All"
	"player_input_optical_tracking" = "Head Tracking"
	"player_choice"             = "Interaction"
	"zero_g"                    = "All"
	"zero_g_traversal"          = "Zero-G Traversal"
	"social"                    = "Social - General"
	"social_invites"            = "Social - Invites"
	"player_emotes"             = "Social - Emotes"
	"default"                   = "Advanced Camera Controls"
	"camera_default"            = "Advanced Camera Controls"
	"advanced_camera_controls"  = "Advanced Camera Controls"
	"spectator"                 = "Electronic Access - Spectator"
	"voip"                      = "VOIP, FOIP and Head Tracking"
	"head_tracking"             = "VOIP, FOIP and Head Tracking"
	"foip"                      = "VOIP, FOIP and Head Tracking"
	"quick_keys"                = "Quick Keys and Interactions"
	"interactions"              = "Quick Keys and Interactions"
	"inner_thought"             = "Quick Keys and Interactions"
}

$remapped = 0
$unchanged = 0

foreach ($bind in $catalog.master_catalog.bind) {
	$actionmap = $bind.actionmap

	if ($scCategories.ContainsKey($actionmap)) {
		$newCategory = $scCategories[$actionmap]
		if ($bind.category -ne $newCategory) {
			$bind.category = $newCategory
			$bind.category_id = $newCategory -replace " ", "_" -replace "-", "_"
			$remapped++
		} else {
			$unchanged++
		}
	} else {
		$unchanged++
	}
}

$catalog.Save($outputFile)

Write-Host "Complete!"
Write-Host "  Remapped: $remapped actions"
Write-Host "  Unchanged: $unchanged actions"
Write-Host "  Output: $outputFile"
