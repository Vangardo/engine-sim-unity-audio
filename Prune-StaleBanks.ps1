param(
    [string]$BankRoot = ''
)

$ErrorActionPreference = 'Stop'
$toolRoot = (Resolve-Path $PSScriptRoot).Path
$BankRoot = if ([string]::IsNullOrWhiteSpace($BankRoot)) {
    Join-Path $toolRoot 'GeneratedBanks'
} else { $BankRoot }
$resolvedRoot = (Resolve-Path -LiteralPath $BankRoot).Path
$removed = [System.Collections.Generic.List[string]]::new()

Get-ChildItem -LiteralPath $resolvedRoot -Filter EngineAudioBank.json -Recurse -File | ForEach-Object {
    $metadata = Get-Content -LiteralPath $_.FullName -Raw | ConvertFrom-Json
    $bankDirectory = $_.Directory.FullName
    if (-not $bankDirectory.StartsWith($resolvedRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Unsafe bank path: $bankDirectory"
    }

    $allowed = [System.Collections.Generic.HashSet[string]]::new(
        [System.StringComparer]::OrdinalIgnoreCase)
    [void]$allowed.Add((Join-Path $bankDirectory $metadata.startClip))
    [void]$allowed.Add((Join-Path $bankDirectory $metadata.shutdownClip))
    foreach ($state in $metadata.states) {
        [void]$allowed.Add((Join-Path $bankDirectory ($state.clip -replace '/', '\')))
    }

    Get-ChildItem -LiteralPath $bankDirectory -Filter *.wav -Recurse -File | ForEach-Object {
        if ($allowed.Contains($_.FullName)) { return }
        if (-not $_.FullName.StartsWith($bankDirectory, [System.StringComparison]::OrdinalIgnoreCase)) {
            throw "Unsafe stale file: $($_.FullName)"
        }
        $removed.Add($_.FullName)
        Remove-Item -LiteralPath $_.FullName -Force
        $metaPath = $_.FullName + '.meta'
        if (Test-Path -LiteralPath $metaPath) {
            Remove-Item -LiteralPath $metaPath -Force
        }
    }

    Get-ChildItem -LiteralPath $bankDirectory -Directory -Recurse |
        Sort-Object { $_.FullName.Length } -Descending |
        ForEach-Object {
            if (Get-ChildItem -LiteralPath $_.FullName -Force) { return }
            Remove-Item -LiteralPath $_.FullName -Force
            $metaPath = $_.FullName + '.meta'
            if (Test-Path -LiteralPath $metaPath) {
                Remove-Item -LiteralPath $metaPath -Force
            }
        }
}

Write-Host "Removed $($removed.Count) stale generated WAV files." -ForegroundColor Green
$removed | ForEach-Object { $_.Substring($resolvedRoot.Length + 1) }
