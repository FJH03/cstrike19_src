# Submit read-only queries to the already running REA Panorama queue.
# The queue worker and IDA session must be started separately; this never opens
# another database or writes to the official binary. Results stay under TEMP.
[CmdletBinding(DefaultParameterSetName = 'Search')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Search')]
    [string]$Pattern,
    [Parameter(ParameterSetName = 'Search')]
    [ValidateSet('literal', 'regex')]
    [string]$Mode = 'literal',
    [Parameter(Mandatory, ParameterSetName = 'Xrefs')]
    [ValidatePattern('^0x[0-9a-fA-F]+$')]
    [string]$Address,
    [Parameter(Mandatory, ParameterSetName = 'Decompile')]
    [ValidatePattern('^0x[0-9a-fA-F]+$')]
    [string[]]$Addresses,
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9_-]{0,99}$')]
    [string]$RequestId = ('query-' + [guid]::NewGuid().ToString('N'))
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
git -C $repoRoot status --short
try {
    $queueRoot = Join-Path $env:TEMP 'csgo2019_work\rea_panorama_queue'
    $statusPath = Join-Path $queueRoot 'status.json'
    if (!(Test-Path -LiteralPath $statusPath -PathType Leaf)) {
        throw 'REA Panorama queue is not initialized.'
    }
    $queueStatus = Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    if ($queueStatus.state -notin @('ready', 'running')) {
        throw "REA Panorama queue is not available: $($queueStatus.state)"
    }
    $null = Get-Process -Id $queueStatus.pid -ErrorAction Stop

    switch ($PSCmdlet.ParameterSetName) {
        'Search' { $toolName = 'search_strings'; $toolArgs = @{ pattern = $Pattern; mode = $Mode } }
        'Xrefs' { $toolName = 'xrefs'; $toolArgs = @{ address = $Address } }
        'Decompile' { $toolName = 'batch_decompile'; $toolArgs = @{ addresses = @($Addresses) } }
    }
    foreach ($suffix in @('.tmp', '.request.json', '.running.json', '.result.json', '.done.json')) {
        if (Test-Path -LiteralPath (Join-Path $queueRoot ($RequestId + $suffix))) {
            throw "Request ID already exists: $RequestId"
        }
    }
    $temporaryPath = Join-Path $queueRoot ($RequestId + '.tmp')
    $requestPath = Join-Path $queueRoot ($RequestId + '.request.json')
    $request = @{ name = $toolName; arguments = $toolArgs; timeoutMs = 300000 }
    $json = $request | ConvertTo-Json -Depth 8
    [System.IO.File]::WriteAllText($temporaryPath, $json, [System.Text.UTF8Encoding]::new($false))
    Move-Item -LiteralPath $temporaryPath -Destination $requestPath
    Write-Output "Submitted $RequestId ($toolName)"
    Write-Output (Join-Path $queueRoot ($RequestId + '.result.json'))
}
finally {
    git -C $repoRoot status --short
}
