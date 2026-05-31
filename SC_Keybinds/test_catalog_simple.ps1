# Simple catalog validation tests
$catalogFile = "master_catalog_correlated.xml"

Write-Host "=== CATALOG VALIDATION TESTS ===" -ForegroundColor Cyan
Write-Host ""

[xml]$catalog = Get-Content $catalogFile
$actionCount = $catalog.master_catalog.bind.Count

Write-Host "Test 1: Catalog Size" -ForegroundColor Yellow
Write-Host "  Total actions: $actionCount"
if ($actionCount -ge 800) {
	Write-Host "  PASS: Has at least 800 actions" -ForegroundColor Green
} else {
	Write-Host "  FAIL: Expected at least 800 actions" -ForegroundColor Red
}
Write-Host ""

Write-Host "Test 2: Known Actions from Screenshots" -ForegroundColor Yellow
$knownActions = @(
	"v_eject",
	"v_close_all_doors",
	"v_open_all_doors",
	"v_afterburner",
	"v_toggle_landing_system",
	"v_autoland",
	"v_ifcs_toggle_esp",
	"v_weapon_preset_attack",
	"emote_wave"
)

$found = 0
foreach ($action in $knownActions) {
	$exists = $catalog.master_catalog.bind | Where-Object { $_.action_name -eq $action }
	if ($exists) {
		Write-Host "  PASS: $action exists (map: $($exists.actionmap))" -ForegroundColor Green
		$found++
	} else {
		Write-Host "  FAIL: $action missing" -ForegroundColor Red
	}
}
Write-Host "  Found $found/$($knownActions.Count) known actions"
Write-Host ""

Write-Host "Test 3: SC Categories" -ForegroundColor Yellow
$expectedCategories = @(
	"Shields and Countermeasures",
	"Movement",
	"Weapons",
	"Cockpit",
	"Seats and Operator Modes"
)

foreach ($cat in $expectedCategories) {
	$count = ($catalog.master_catalog.bind | Where-Object { $_.category -eq $cat }).Count
	if ($count -gt 0) {
		Write-Host "  PASS: $cat ($count actions)" -ForegroundColor Green
	} else {
		Write-Host "  FAIL: $cat missing" -ForegroundColor Red
	}
}
Write-Host ""

Write-Host "Test 4: Profile Matching" -ForegroundColor Yellow
$profileFile = "C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_Derek_exported.xml"
if (Test-Path $profileFile) {
	[xml]$profile = Get-Content $profileFile

	$profileActions = @()
	foreach ($map in $profile.ActionMaps.actionmap) {
		foreach ($act in $map.action) {
			$profileActions += $act.name
		}
	}

	$matched = 0
	foreach ($profileAction in $profileActions) {
		$exists = $catalog.master_catalog.bind | Where-Object { $_.action_name -eq $profileAction }
		if ($exists) { $matched++ }
	}

	$pct = [math]::Round(($matched / $profileActions.Count) * 100, 1)
	Write-Host "  Profile has $($profileActions.Count) actions"
	Write-Host "  Catalog matches $matched actions ($pct%)"

	if ($pct -ge 95) {
		Write-Host "  PASS: At least 95% match" -ForegroundColor Green
	} else {
		Write-Host "  FAIL: Less than 95% match" -ForegroundColor Red
	}
} else {
	Write-Host "  SKIP: Profile not found" -ForegroundColor Yellow
}
Write-Host ""

Write-Host "Test 5: Data Integrity" -ForegroundColor Yellow
$missingActionmap = ($catalog.master_catalog.bind | Where-Object { -not $_.actionmap }).Count
$missingContext = ($catalog.master_catalog.bind | Where-Object { -not $_.context }).Count
$missingCategory = ($catalog.master_catalog.bind | Where-Object { -not $_.category }).Count

if ($missingActionmap -eq 0) {
	Write-Host "  PASS: All actions have actionmap" -ForegroundColor Green
} else {
	Write-Host "  FAIL: $missingActionmap actions missing actionmap" -ForegroundColor Red
}

if ($missingContext -eq 0) {
	Write-Host "  PASS: All actions have context" -ForegroundColor Green
} else {
	Write-Host "  FAIL: $missingContext actions missing context" -ForegroundColor Red
}

if ($missingCategory -eq 0) {
	Write-Host "  PASS: All actions have category" -ForegroundColor Green
} else {
	Write-Host "  FAIL: $missingCategory actions missing category" -ForegroundColor Red
}

Write-Host ""
Write-Host "=== TESTS COMPLETE ===" -ForegroundColor Cyan
