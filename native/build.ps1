# Run in a Visual Studio 2022 x64 Developer PowerShell with the Windows 11 SDK.
$ErrorActionPreference = 'Stop'
if (!$env:WindowsSdkDir -or !$env:WindowsSDKVersion -or !(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Run this script in x64 Developer PowerShell with MSVC and the Windows 11 SDK.'
}

$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo 'build'
$dist = Join-Path $repo 'dist'
$windows = Join-Path $env:WindowsSdkDir "UnionMetadata\$env:WindowsSDKVersion\Windows.winmd"
if (!(Test-Path -LiteralPath $windows)) { throw "Windows SDK metadata missing: $windows" }
New-Item -ItemType Directory -Force -Path $build, $dist | Out-Null

function Get-PackageFiles($name, $version, $hash) {
    $archive = Join-Path $build "$name.$version.zip"
    $folder = Join-Path $build "$name.$version"
    if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash $archive).Hash -ne $hash) {
        $url = "https://api.nuget.org/v3-flatcontainer/$name/$version/$name.$version.nupkg"
        curl.exe --fail --silent --show-error --location --retry 3 --output $archive $url
        if ($LASTEXITCODE -or (Get-FileHash $archive).Hash -ne $hash) { throw "Failed to verify $name" }
    }
    Expand-Archive -LiteralPath $archive -DestinationPath $folder -Force
    return $folder
}

# The C++/WinRT projection needs all types referenced by the WinUI metadata.
$cpp = Get-PackageFiles 'microsoft.windows.cppwinrt' '2.0.250303.1' '955E3051B35DB1C00177ED14AB6B7B995C3B32A53FDB6C184EA53B1DBA66E439'
$foundation = Get-PackageFiles 'microsoft.windowsappsdk.foundation' '1.8.260803002' 'B9232041AFD605B606C6F78F442D92EAD0076453F1F2A3260D2B7F8089BCAB0E'
$ui = Get-PackageFiles 'microsoft.windowsappsdk.winui' '1.8.260803003' 'BDF72C0CBC385BA6E6AB916B17D3AA00950811C9D6372D11AC2F32F1C83F2496'
$interactive = Get-PackageFiles 'microsoft.windowsappsdk.interactiveexperiences' '1.8.260708001' '496EEA92D353B5D3601B67353F06DCADD6D2D9B635575ACEBE6E42587DBFAD76'
$web = Get-PackageFiles 'microsoft.web.webview2' '1.0.3179.45' '70BD381C5D67F97A6A80294001CDE125AB5B24B6D36098AD901D8E15EFD752D0'

$metadata = @($windows, "$ui\metadata", "$interactive\metadata\10.0.18362.0", "$foundation\metadata", "$web\lib\Microsoft.Web.WebView2.Core.winmd")
& "$cpp\bin\cppwinrt.exe" -input $metadata -output "$build\generated"
if ($LASTEXITCODE) { throw 'C++/WinRT projection failed' }

Push-Location $PSScriptRoot
try {
    rc.exe /nologo /fo "$build\app.res" app.rc
    if ($LASTEXITCODE) { throw 'Resource compilation failed' }
    $options = @(
        '/nologo', '/std:c++20', '/EHsc', '/utf-8', '/MT', '/O1', '/W4', '/bigobj', '/MP',
        '/DNOMINMAX', '/DUNICODE', '/D_UNICODE', '/DWIN32_LEAN_AND_MEAN',
        "/I$build\generated", "/I$ui\include", "/I$foundation\include", "/Fo$build/", "/Fe$dist\ChargeLimit.exe",
        'tray.cpp', 'panel.cpp', 'charge.cpp', "$build\app.res",
        '/link', '/SUBSYSTEM:WINDOWS', '/MANIFEST:NO', '/OPT:REF', '/OPT:ICF',
        'user32.lib', 'shell32.lib', 'comctl32.lib', 'advapi32.lib', 'uuid.lib', 'windowsapp.lib',
        "$foundation\lib\native\x64\Microsoft.WindowsAppRuntime.Bootstrap.lib"
    )
    cl.exe @options
    if ($LASTEXITCODE) { throw 'Build failed' }
    Copy-Item -LiteralPath "$foundation\runtimes\win-x64\native\Microsoft.WindowsAppRuntime.Bootstrap.dll" -Destination $dist -Force
    Write-Host "Built $dist\ChargeLimit.exe"
} finally {
    Pop-Location
}
