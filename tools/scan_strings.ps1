param(
	[string]$Path = 'E:\steam\steamapps\common\csgo legacy\csgo\bin\client_panorama.dll',
	[string[]]$Keywords = @('MyPersonaAPI','LobbyAPI','InventoryAPI','FriendsListAPI','GameTypesAPI','CUiComponent_','PanoramaComponent_','GetFriendStatusBucket','ActionMatchmaking')
)
$bytes = [System.IO.File]::ReadAllBytes($Path)
Write-Output ("file = $Path  size = " + $bytes.Length)

$sb = New-Object System.Text.StringBuilder
$found = @{}
foreach ($k in $Keywords) { $found[$k] = New-Object System.Collections.Generic.List[string] }

$i = 0
while ($i -lt $bytes.Length) {
	$b = $bytes[$i]
	if ($b -ge 32 -and $b -lt 127) {
		[void]$sb.Append([char]$b)
		$i++
		continue
	}
	if ($sb.Length -ge 5) {
		$s = $sb.ToString()
		foreach ($k in $Keywords) {
			if ($s.Contains($k) -and $found[$k].Count -lt 25) { [void]$found[$k].Add($s) }
		}
	}
	[void]$sb.Clear()
	$i++
}
if ($sb.Length -ge 5) {
	$s = $sb.ToString()
	foreach ($k in $Keywords) { if ($s.Contains($k) -and $found[$k].Count -lt 25) { [void]$found[$k].Add($s) } }
}

foreach ($k in $Keywords) {
	$u = $found[$k] | Sort-Object -Unique
	Write-Output ("=== {0} : {1} hits ===" -f $k, $u.Count)
	$u | Select-Object -First 25 | ForEach-Object { "    " + $_ }
}
