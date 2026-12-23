[CmdletBinding()]
param(
    [string]$Message = "Update Lion's Den",
    [switch]$Yes
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
function Invoke-Git {
    & git @args
    if ($LASTEXITCODE -ne 0) { throw "Git failed (exit $LASTEXITCODE)." }
}
if ((Invoke-Git branch --show-current) -ne 'main') { throw 'Switch to main first.' }
if ((Invoke-Git remote get-url natha) -ne 'https://github.com/NathaTheLion/NathasReader.git') {
    throw 'Unexpected release remote. Refusing to deploy.'
}
if ((Invoke-Git remote get-url --push natha) -ne 'https://github.com/NathaTheLion/NathasReader.git') {
    throw 'Unexpected release push URL. Refusing to deploy.'
}
# An API deployment may already have published our exact working files.
# Only synchronize the Git index when every remote-changed file matches;
# never discard local content or overwrite changes we have not reviewed.
Invoke-Git fetch natha main
$local = Invoke-Git rev-parse HEAD
$remote = Invoke-Git rev-parse FETCH_HEAD
if ($local -ne $remote) {
    & git merge-base --is-ancestor $local $remote
    if ($LASTEXITCODE -eq 0) {
        & git diff --cached --quiet
        if ($LASTEXITCODE -ne 0) { throw 'Remote advanced and staged changes exist; refusing to synchronize.' }
        $paths = @(Invoke-Git diff --name-only --no-renames $local $remote)
        foreach ($path in $paths) {
            $spec = "${remote}:$path"
            $expected = & git rev-parse --verify $spec 2>$null
            if ($LASTEXITCODE -ne 0) {
                if (Test-Path -LiteralPath $path) { throw "Remote deleted $path but it exists locally." }
            } else {
                if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Remote changed $path; local file missing." }
                $actual = Invoke-Git hash-object "--path=$path" -- $path
                if ($actual -ne $expected) { throw "Remote changed $path; local contents differ. Review before deployment." }
            }
        }
        Invoke-Git reset --mixed $remote
    } else {
        & git merge-base --is-ancestor $remote $local
        if ($LASTEXITCODE -ne 0) { throw 'Local and remote main diverged. Review before deployment.' }
    }
}
$changes = @(Invoke-Git status --short)
if ($changes.Count -gt 0) {
    $changes | Write-Host
    if (-not $Yes -and (Read-Host 'Commit and publish ALL these project changes? [y/N]') -notmatch '^(y|yes)$') {
        Write-Host 'Deployment cancelled.'
        exit 1
    }
    Invoke-Git add -A
    Invoke-Git commit -m $Message
}
Invoke-Git push natha main
Write-Host 'GitHub Actions will test, build and publish the next version automatically.'
Write-Host 'https://github.com/NathaTheLion/NathasReader/actions/workflows/build.yml'
Write-Host 'Permanent CIA: https://github.com/NathaTheLion/NathasReader/releases/latest/download/LionDen.cia'
