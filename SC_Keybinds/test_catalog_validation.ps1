# Comprehensive catalog validation tests
# This script validates that the catalog matches Star Citizen's actual structure

param(
	[Parameter(Mandatory=$false)]
	[string]$CatalogFile = "master_catalog_correlated.xml",

	[Parameter(Mandatory=$false)]
	[string]$ProfileFile = "C:\Program Files\Roberts Space Industries\StarCitizen\LIVE\USER\Client\0\Controls\Mappings\layout_Derek_exported.xml"
)

Write-Host "=== CATALOG VALIDATION TESTS ===" -ForegroundColor Cyan
Write-Host ""

$testsPassed = 0
$testsFailed = 0

function Test-Condition {
	param(
		[string]$TestName,
		[bool]$Condition,
		[string]$ExpectedValue = "",
		[string]$ActualValue = ""
	)

	if ($Condition) {
		Write-Host "✓ PASS: $TestName" -ForegroundColor Green
		$script:testsPassed++
	} else {
		Write-Host "✗ FAIL: $TestName" -ForegroundColor Red
		if ($ExpectedValue -or $ActualValue) {
			Write-Host "  Expected: $ExpectedValue" -ForegroundColor Yellow
			Write-Host "  Actual:   $ActualValue" -ForegroundColor Yellow
		}
		$script:testsFailed++
	}
}

# Test 1: Catalog file exists and is valid XML
Write-Host "Test Group 1: File Validation" -ForegroundColor Yellow
Write-Host "------------------------------"

$catalogExists = Test-Path $CatalogFile
Test-Condition "Catalog file exists" $catalogExists

if (-not $catalogExists) {
	Write-Host "`nERROR: Catalog file not found. Exiting." -ForegroundColor Red
	exit 1
}

try {
	[xml]$catalog = Get-Content $CatalogFile
	Test-Condition "Catalog is valid XML" $true
} catch {
	Test-Condition "Catalog is valid XML" $false
	Write-Host "`nERROR: Catalog is not valid XML. Exiting." -ForegroundColor Red
	exit 1
}

Write-Host ""

# Test 2: Catalog structure and size
Write-Host "Test Group 2: Catalog Structure" -ForegroundColor Yellow
Write-Host "--------------------------------"

$actionCount = $catalog.master_catalog.bind.Count
Test-Condition "Catalog has actions" ($actionCount -gt 0) "" "$actionCount actions"
Test-Condition "Catalog has expected minimum actions (at least 800)" ($actionCount -ge 800) ">=800" $actionCount

# Test required attributes exist
$sampleBind = $catalog.master_catalog.bind[0]
Test-Condition "Bind has 'action_name' attribute" ($null -ne $sampleBind.action_name)
Test-Condition "Bind has 'actionmap' attribute" ($null -ne $sampleBind.actionmap)
Test-Condition "Bind has 'category' attribute" ($null -ne $sampleBind.category)
Test-Condition "Bind has 'context' attribute" ($null -ne $sampleBind.context)
Test-Condition "Bind has 'description' attribute" ($null -ne $sampleBind.description)

Write-Host ""

# Test 3: Known actions from screenshots exist
Write-Host "Test Group 3: Known Actions from Screenshots" -ForegroundColor Yellow
Write-Host "---------------------------------------------"

# Actions visible in your screenshots
$knownActions = @(
	@{ name="v_eject"; actionmap="seat_general"; context="Ship" }
	@{ name="v_close_all_doors"; actionmap="spaceship_general"; context="Ship" }
	@{ name="v_open_all_doors"; actionmap="spaceship_general"; context="Ship" }
	@{ name="v_afterburner"; actionmap="spaceship_movement"; context="Ship" }
	@{ name="v_toggle_landing_system"; actionmap="spaceship_movement"; context="Ship" }
	@{ name="v_autoland"; actionmap="spaceship_movement"; context="Ship" }
	@{ name="v_ifcs_toggle_esp"; actionmap="spaceship_movement"; context="Ship" }
	@{ name="v_weapon_preset_attack"; actionmap="spaceship_weapons"; context="Ship" }
	@{ name="v_target_cycle_friendly_fwd"; actionmap="spaceship_targeting"; context="Ship" }
	@{ name="emote_wave"; actionmap="player_emotes"; context="On Foot" }
)

foreach ($known in $knownActions) {
	$found = $catalog.master_catalog.bind | Where-Object { 
		$_.action_name -eq $known.name 
	}

	if ($found) {
		$correctMap = ($found.actionmap -eq $known.actionmap)
		$correctContext = ($found.context -eq $known.context)

		Test-Condition "Action '$($known.name)' exists" $true
		Test-Condition "  → has correct actionmap ($($known.actionmap))" $correctMap $known.actionmap $found.actionmap
		Test-Condition "  → has correct context ($($known.context))" $correctContext $known.context $found.context
	} else {
		Test-Condition "Action '$($known.name)' exists" $false
	}
}

Write-Host ""

# Test 4: Category structure matches SC screenshots
Write-Host "Test Group 4: Star Citizen Category Structure" -ForegroundColor Yellow
Write-Host "----------------------------------------------"

# Categories visible in your screenshots
$expectedCategories = @(
	"Shields and Countermeasures",
	"Power",
	"HUD",
	"Lights",
	"Mobiglas",
	"Seats and Operator Modes",
	"Cockpit",
	"Multi Function Displays (MFD)",
	"View",
	"Movement",
	"Quantum Travel",
	"Docking",
	"Targeting",
	"Radar",
	"Scanning",
	"Mining",
	"Salvage",
	"Weapons",
	"Missiles",
	"All",
	"Social - Emotes"
)

$actualCategories = $catalog.master_catalog.bind | 
	Select-Object -ExpandProperty category -Unique | 
	Sort-Object

foreach ($expectedCat in $expectedCategories) {
	$exists = $actualCategories -contains $expectedCat
	Test-Condition "Category '$expectedCat' exists" $exists
}

Write-Host ""

# Test 5: Profile matching
Write-Host "Test Group 5: Profile Matching" -ForegroundColor Yellow
Write-Host "-------------------------------"

if (Test-Path $ProfileFile) {
	[xml]$profile = Get-Content $ProfileFile

	$profileActions = @()
	foreach ($actionmap in $profile.ActionMaps.actionmap) {
		foreach ($action in $actionmap.action) {
			$profileActions += @{
				name = $action.name
				map = $actionmap.name
			}
		}
	}

	$profileActionCount = $profileActions.Count
	Test-Condition "Profile loaded successfully" $true "" "$profileActionCount actions"

	# Check if profile actions exist in catalog
	$matchCount = 0
	$missingActions = @()

	foreach ($profileAction in $profileActions) {
		$found = $catalog.master_catalog.bind | Where-Object {
			$_.action_name -eq $profileAction.name -and
			$_.actionmap -eq $profileAction.map
		}

		if ($found) {
			$matchCount++
		} else {
			$missingActions += "$($profileAction.name) ($($profileAction.map))"
		}
	}

	$matchPercentage = [math]::Round(($matchCount / $profileActionCount) * 100, 1)
	$matchMsg = "$matchPercentage% ($matchCount/$profileActionCount)"
	Test-Condition "Profile actions match catalog (at least 95%)" ($matchPercentage -ge 95) ">=95%" $matchMsg

	if ($missingActions.Count -gt 0 -and $missingActions.Count -le 10) {
		Write-Host "  Missing actions from catalog:" -ForegroundColor Yellow
		$missingActions | Select-Object -First 10 | ForEach-Object {
			Write-Host "    - $_" -ForegroundColor Yellow
		}
	} elseif ($missingActions.Count -gt 10) {
		Write-Host "  $($missingActions.Count) actions missing from catalog" -ForegroundColor Yellow
		Write-Host "  First 10:" -ForegroundColor Yellow
		$missingActions | Select-Object -First 10 | ForEach-Object {
			Write-Host "    - $_" -ForegroundColor Yellow
		}
	}

} else {
	Write-Host "  SKIP: Profile file not found at $ProfileFile" -ForegroundColor Yellow
}

Write-Host ""

# Test 6: Context distribution
Write-Host "Test Group 6: Context Distribution" -ForegroundColor Yellow
Write-Host "-----------------------------------"

$contextCounts = $catalog.master_catalog.bind | Group-Object context | Sort-Object Count -Descending

foreach ($ctx in $contextCounts) {
	Write-Host "  $($ctx.Name): $($ctx.Count) actions" -ForegroundColor Cyan
}

Test-Condition "Ship context has most actions" ($contextCounts[0].Name -eq "Ship")
Test-Condition "Ship context has 500+ actions" ($contextCounts[0].Count -ge 500) ">=500" $contextCounts[0].Count

Write-Host ""

# Test 7: Regex pattern validation (simulate C++ parser)
Write-Host "Test Group 7: C++ Regex Compatibility" -ForegroundColor Yellow
Write-Host "--------------------------------------"

$content = Get-Content $CatalogFile -Raw

# This is the C++ regex pattern - use single quotes to avoid escaping issues
$cppPattern = '<bind\s+stable_id="([^"]+)"\s+normalized_token="([^"]+)"\s+context_id="([^"]+)"\s+context="([^"]+)"\s+category_id="([^"]+)"\s+category="([^"]+)"\s+action_name="([^"]+)"\s+description="([^"]+)"\s+mode="([^"]+)"(?:\s+actionmap="([^"]+)")?\s*/?>'

$regexMatches = [regex]::Matches($content, $cppPattern)
$regexCount = $regexMatches.Count

Test-Condition "C++ regex pattern matches actions" ($regexCount -gt 0) "" "$regexCount matches"
Test-Condition "Regex matches all catalog entries" ($regexCount -eq $actionCount) $actionCount $regexCount

# Verify actionmap is captured
$firstMatch = $regexMatches[0]
$actionmapCaptured = ($firstMatch.Groups[10].Value -ne "")
Test-Condition "Regex captures actionmap attribute" $actionmapCaptured

if ($actionmapCaptured) {
	Write-Host "  Sample captured actionmap: '$($firstMatch.Groups[10].Value)'" -ForegroundColor Cyan
}

Write-Host ""

# Test 8: Data integrity
Write-Host "Test Group 8: Data Integrity" -ForegroundColor Yellow
Write-Host "-----------------------------"

$actionsWithoutActionmap = $catalog.master_catalog.bind | Where-Object { 
	[string]::IsNullOrWhiteSpace($_.actionmap) 
}
Test-Condition "All actions have actionmap" ($actionsWithoutActionmap.Count -eq 0) "0" $actionsWithoutActionmap.Count

$actionsWithoutContext = $catalog.master_catalog.bind | Where-Object { 
	[string]::IsNullOrWhiteSpace($_.context) 
}
Test-Condition "All actions have context" ($actionsWithoutContext.Count -eq 0) "0" $actionsWithoutContext.Count

$actionsWithoutCategory = $catalog.master_catalog.bind | Where-Object { 
	[string]::IsNullOrWhiteSpace($_.category) 
}
Test-Condition "All actions have category" ($actionsWithoutCategory.Count -eq 0) "0" $actionsWithoutCategory.Count

Write-Host ""

# Summary
Write-Host "=== TEST SUMMARY ===" -ForegroundColor Cyan
Write-Host "Total Tests: $($testsPassed + $testsFailed)"
Write-Host "Passed: $testsPassed" -ForegroundColor Green
Write-Host "Failed: $testsFailed" -ForegroundColor $(if ($testsFailed -eq 0) { "Green" } else { "Red" })
Write-Host ""

if ($testsFailed -eq 0) {
	Write-Host "SUCCESS: ALL TESTS PASSED!" -ForegroundColor Green
	exit 0
} else {
	Write-Host "FAILURE: SOME TESTS FAILED" -ForegroundColor Red
	exit 1
}
