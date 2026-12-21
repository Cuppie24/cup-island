# The same unpackaged activatable-class entries as the SDK's
# Microsoft.WindowsAppSDK.SelfContained.targets, for a Ninja build.
param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference = 'Stop'
$source = Join-Path $Root 'framework'
$dest = Join-Path $Root 'runtime'
New-Item -ItemType Directory -Force $dest | Out-Null
Get-ChildItem $source -File | Where-Object {
    $_.Extension -in '.dll','.pri','.winmd' -or $_.Name -like 'Microsoft.WindowsAppRuntime.Release*'
} | Copy-Item -Destination $dest -Force
Get-ChildItem $source -Directory | Where-Object {
    $_.Name -eq 'Microsoft.UI.Xaml' -or (Get-ChildItem $_.FullName -Filter '*.mui')
} | Copy-Item -Destination $dest -Recurse -Force
Copy-Item "$Root\sdk\license.txt" "$dest\WindowsAppSDK-LICENSE.txt" -Force
# The C++ island itself uses /MT. WinUI's prebuilt DLLs need the VC runtime.
$crt = Get-ChildItem "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT" -Directory | Select-Object -First 1
if (-not $crt) { throw 'The x64 Visual C++ redistributable files are missing.' }
Copy-Item "$($crt.FullName)\*.dll" $dest -Force
$libraries = (Get-ChildItem $dest -File -Filter '*.dll').Name
[xml]$appx = Get-Content "$source\AppxManifest.xml" -Raw
$lines = @('<assembly manifestVersion="1.0" xmlns="urn:schemas-microsoft-com:asm.v1" xmlns:v3="urn:schemas-microsoft-com:asm.v3" xmlns:rt="urn:schemas-microsoft-com:winrt.v1">')
foreach ($entry in $appx.Package.Extensions.Extension) {
    $server = $entry.InProcessServer
    # WebView2 is separately distributed and is used by none of these controls.
    if (!$server -or $server.Path -eq 'Microsoft.Web.WebView2.Core.dll') { continue }
    if ($libraries -notcontains $server.Path) {
        throw "Missing WinRT server $($server.Path)"
    }
    $lines += '<v3:file name="' + $server.Path + '">'
    foreach ($type in $server.ActivatableClass) {
        $lines += '<rt:activatableClass name="' + $type.ActivatableClassId + '" threadingModel="both"/>'
    }
    $lines += '</v3:file>'
}
$lines += '</assembly>'
$lines | Set-Content "$Root\winui.manifest" -Encoding UTF8
