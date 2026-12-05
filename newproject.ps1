[CmdletBinding()]
param(
    [string]$Template,
    [string]$Name,
    [string]$Output = '.',
    [switch]$List,
    [switch]$Help
)

$ErrorActionPreference = 'Stop'

if ($Help) {
    Write-Output @'
Usage: newproject.bat [-Template NetworkGame] [-Name MyGame] [-Output C:\Games]
       newproject.bat -List

Creates <Output>\<Name> from a directory in Templates.
Missing template and project name are requested interactively.
Output defaults to the current directory. Existing projects are preserved.
Project names must be valid C++ identifiers and Windows directory names.

Build in an x64 Visual Studio developer command prompt with CMake and Ninja:
    cd C:\Games\MyGame
    cmake --preset Debug
    cmake --build --preset Debug
'@
    exit 0
}

$createdProjectPath = $null
try {
    $templatesRoot = Join-Path $PSScriptRoot 'Templates'
    $templates = @(Get-ChildItem -LiteralPath $templatesRoot -Directory | Sort-Object Name)
    if ($templates.Count -eq 0) {
        throw 'No templates found in Templates.'
    }
    if ($List) {
        $templates | Select-Object -ExpandProperty Name
        exit 0
    }

    if (-not $Template) {
        Write-Host 'Available templates'
        $templates | ForEach-Object { Write-Host "  $($_.Name)" }
        $Template = Read-Host 'Template'
    }
    $selectedTemplate = $templates | Where-Object { $_.Name -eq $Template }
    if (-not $selectedTemplate) {
        throw "Unknown template '$Template'. Use -List to see available templates."
    }
    if (-not $Name) {
        $Name = Read-Host 'Project name'
    }
    if ($Name -cnotmatch '^[A-Za-z_][A-Za-z0-9_]*$' -or
        $Name -match '^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$') {
        throw 'Project name must be a C++ identifier and a valid Windows directory name.'
    }

    $outputPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
    $projectPath = Join-Path $outputPath $Name
    if (Test-Path -LiteralPath $projectPath) {
        throw "Destination already exists: $projectPath"
    }

    [IO.Directory]::CreateDirectory($outputPath) | Out-Null
    # New-Item without -Force fails if another invocation created the same project.
    $createdProjectPath = (New-Item -Path $outputPath -Name $Name -ItemType Directory).FullName

    # Latin-1 maps bytes one-to-one, preserving source encodings and line endings.
    $encoding = [Text.Encoding]::GetEncoding(28591)
    foreach ($file in Get-ChildItem -LiteralPath $selectedTemplate.FullName -Recurse -File -Force) {
        $relativePath = $file.FullName.Substring($selectedTemplate.FullName.Length + 1)
        if ($relativePath -match '(^|[\\/])(Temp|out|\.vs|__pycache__)([\\/]|$)' -or
            $file.Extension -eq '.pyc') {
            continue
        }
        $destination = Join-Path $createdProjectPath $relativePath.Replace('TemplateGameName', $Name)
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($destination)) | Out-Null
        $bytes = [IO.File]::ReadAllBytes($file.FullName)
        $content = $encoding.GetString($bytes)
        if ($content.Contains('TemplateGameName')) {
            if ($content.Contains([string][char]0)) {
                throw "Project name placeholder in a binary file: $relativePath"
            }
            $bytes = $encoding.GetBytes($content.Replace('TemplateGameName', $Name))
        }
        [IO.File]::WriteAllBytes($destination, $bytes)
    }

    # Keep machine-specific engine paths in the standard local CMake presets file.
    $configurePresets = @()
    $buildPresets = @()
    foreach ($configuration in @('Debug', 'Release', 'RelWithDebInfo', 'MinSizeRel', 'Retail')) {
        $configurePresets += [ordered]@{
            name = $configuration
            generator = 'Ninja'
            binaryDir = '${sourceDir}/out/build/${presetName}'
            cacheVariables = [ordered]@{
                CMAKE_BUILD_TYPE = $configuration
                BIENGINE_ROOT = $PSScriptRoot.Replace('\', '/')
            }
        }
        $buildPresets += [ordered]@{
            name = $configuration
            configurePreset = $configuration
        }
    }
    $presets = [ordered]@{
        version = 3
        configurePresets = $configurePresets
        buildPresets = $buildPresets
    }
    $presetsPath = Join-Path $createdProjectPath 'CMakeUserPresets.json'
    if (Test-Path -LiteralPath $presetsPath) {
        throw 'Template already contains CMakeUserPresets.json, which is generated locally.'
    }
    $utf8 = New-Object Text.UTF8Encoding($false)
    [IO.File]::WriteAllText($presetsPath, ($presets | ConvertTo-Json -Depth 8) + "`n", $utf8)

    $createdProjectPath = $null
    Write-Host "Created project: $projectPath"
    Write-Host 'Open the project folder in Visual Studio, or use cmake --preset Debug in an x64 developer command prompt.'
}
catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
finally {
    if ($createdProjectPath -and (Test-Path -LiteralPath $createdProjectPath)) {
        # Only a project directory successfully created by this invocation is removed.
        $resolvedProjectPath = [IO.Path]::GetFullPath($createdProjectPath)
        $expectedProjectPath = [IO.Path]::GetFullPath((Join-Path $outputPath $Name))
        if ($resolvedProjectPath -ne $expectedProjectPath) {
            throw 'Unexpected project directory path.'
        }
        Remove-Item -LiteralPath $resolvedProjectPath -Recurse -Force
    }
}
