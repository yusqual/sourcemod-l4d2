<#
 * @brief SourceMod Monorepo 统一编译脚本。
 *
 * 使用顶层 sdk/spcomp.exe 与 sdk/include/ 编译仓库内的 SourcePawn 插件（.sp -> .smx）。
 * 支持编译全部子项目、指定子项目或单个 .sp 文件，自动忽略 *_old.sp 备份文件。
 *
 * 用法示例：
 *   .\build.ps1
 *   .\build.ps1 -Project Speedrun-Tas-Tools
 *   .\build.ps1 -Target Speedrun-Tas-Tools\scripting\SpeedrunTastools.sp
 #>
[CmdletBinding()]
param(
    [string]$Project = "",
    [string]$Target = ""
)

$ErrorActionPreference = "Stop"

<#
 * @brief 解析需要编译的 SourcePawn 源文件列表。
 *
 * 根据传入的 Target 或 Project 参数扫描 Monorepo 下的 .sp 文件，
 * 自动跳过 sdk 目录、非项目目录及 *_old.sp 历史备份文件。
 *
 * @param[in] RepoRoot   Monorepo 根目录绝对路径。
 * @param[in] ProjectName 指定编译的子项目目录名；为空表示扫描全部子项目。
 * @param[in] TargetPath  指定编译的单个 .sp 文件路径（相对或绝对）；优先级高于 ProjectName。
 * @return                匹配到的 .sp 文件 FileInfo 数组。
 #>
function Get-PluginSourceFiles {
    param(
        [Parameter(Mandatory = $true)][string]$RepoRoot,
        [string]$ProjectName = "",
        [string]$TargetPath = ""
    )

    if (-not [string]::IsNullOrWhiteSpace($TargetPath)) {
        $resolved = if ([System.IO.Path]::IsPathRooted($TargetPath)) {
            $TargetPath
        } else {
            Join-Path $RepoRoot $TargetPath
        }
        if (-not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
            throw "指定的源文件不存在: $resolved"
        }
        return @(Get-Item -LiteralPath $resolved)
    }

    $projectDirs = if (-not [string]::IsNullOrWhiteSpace($ProjectName)) {
        $projPath = Join-Path $RepoRoot $ProjectName
        if (-not (Test-Path -LiteralPath $projPath -PathType Container)) {
            throw "指定的子项目目录不存在: $projPath"
        }
        @(Get-Item -LiteralPath $projPath)
    } else {
        Get-ChildItem -LiteralPath $RepoRoot -Directory | Where-Object {
            $_.Name -notin @(".git", ".vscode", ".claude", "sdk", "tmp", "bak")
        }
    }

    $files = @()
    foreach ($dir in $projectDirs) {
        $scriptingDir = Join-Path $dir.FullName "scripting"
        if (-not (Test-Path -LiteralPath $scriptingDir -PathType Container)) {
            continue
        }
        $found = Get-ChildItem -LiteralPath $scriptingDir -Filter "*.sp" -File | Where-Object {
            $_.Name -notlike "*_old.sp"
        }
        $files += $found
    }

    return $files
}

<#
 * @brief 收集 Monorepo 中所有子项目对外暴露的 scripting/include 目录。
 *
 * 用于支持跨子项目可选联动（例如插件 A 引用插件 B 暴露的公共 API 头文件）。
 *
 * @param[in] RepoRoot Monorepo 根目录绝对路径。
 * @return             所有存在的 <project>/scripting/include 绝对路径数组。
 #>
function Get-CrossProjectIncludeDirs {
    param(
        [Parameter(Mandatory = $true)][string]$RepoRoot
    )

    $incDirs = @()
    $projectDirs = Get-ChildItem -LiteralPath $RepoRoot -Directory | Where-Object {
        $_.Name -notin @(".git", ".vscode", ".claude", "sdk", "tmp", "bak")
    }
    foreach ($dir in $projectDirs) {
        $incPath = Join-Path $dir.FullName "scripting\include"
        if (Test-Path -LiteralPath $incPath -PathType Container) {
            $incDirs += $incPath
        }
    }
    return $incDirs
}

<#
 * @brief 调用顶层 SDK 编译器编译单个 SourcePawn 插件。
 *
 * 按优先级自动装配头文件目录：
 *   1) 当前项目 <project>/scripting/include
 *   2) 其他子项目 <other-project>/scripting/include（支持跨插件可选联动）
 *   3) 顶层共享 sdk/include
 *   4) 当前源码目录 <project>/scripting
 * 并将生成的 .smx 输出至 <project>/plugins/。
 *
 * @param[in] SpCompPath        spcomp.exe 的绝对路径。
 * @param[in] SdkIncDir         顶层共享 sdk/include 目录的绝对路径。
 * @param[in] CrossIncDirs      Monorepo 中所有子项目 scripting/include 目录路径数组。
 * @param[in] SourceFile        待编译的 .sp 文件对象。
 * @return                      $true 表示编译成功，$false 表示编译失败。
 #>
function Invoke-PluginCompile {
    param(
        [Parameter(Mandatory = $true)][string]$SpCompPath,
        [Parameter(Mandatory = $true)][string]$SdkIncDir,
        [string[]]$CrossIncDirs = @(),
        [Parameter(Mandatory = $true)][System.IO.FileInfo]$SourceFile
    )

    $scriptingDir = $SourceFile.Directory.FullName
    $projectDir = $SourceFile.Directory.Parent.FullName
    $pluginsDir = Join-Path $projectDir "plugins"
    if (-not (Test-Path -LiteralPath $pluginsDir -PathType Container)) {
        New-Item -ItemType Directory -Path $pluginsDir -Force | Out-Null
    }

    $outFile = Join-Path $pluginsDir ($SourceFile.BaseName + ".smx")
    $argsList = @($SourceFile.FullName)

    $localIncDir = Join-Path $scriptingDir "include"
    if (Test-Path -LiteralPath $localIncDir -PathType Container) {
        $argsList += "-i$localIncDir"
    }

    foreach ($crossDir in $CrossIncDirs) {
        if ($crossDir -ne $localIncDir) {
            $argsList += "-i$crossDir"
        }
    }

    $argsList += "-i$SdkIncDir"
    $argsList += "-i$scriptingDir"
    $argsList += "-o$outFile"

    Write-Host "==> 编译 $($SourceFile.FullName)" -ForegroundColor Cyan
    & $SpCompPath @argsList
    $exitCode = $LASTEXITCODE

    if ($exitCode -eq 0) {
        Write-Host "    [OK] 输出: $outFile" -ForegroundColor Green
        return $true
    }

    Write-Host "    [FAIL] 退出码: $exitCode" -ForegroundColor Red
    return $false
}

$repoRoot = $PSScriptRoot
$spComp = Join-Path $repoRoot "sdk\spcomp.exe"
$sdkInclude = Join-Path $repoRoot "sdk\include"

if (-not (Test-Path -LiteralPath $spComp -PathType Leaf)) {
    throw "未找到编译器: $spComp"
}
if (-not (Test-Path -LiteralPath $sdkInclude -PathType Container)) {
    throw "未找到共享头文件目录: $sdkInclude"
}

$crossIncludeDirs = Get-CrossProjectIncludeDirs -RepoRoot $repoRoot
$sourceFiles = Get-PluginSourceFiles -RepoRoot $repoRoot -ProjectName $Project -TargetPath $Target
if ($sourceFiles.Count -eq 0) {
    Write-Warning "未找到可编译的 .sp 源文件。"
    exit 0
}

$failed = 0
foreach ($file in $sourceFiles) {
    if (-not (Invoke-PluginCompile -SpCompPath $spComp -SdkIncDir $sdkInclude -CrossIncDirs $crossIncludeDirs -SourceFile $file)) {
        $failed++
    }
}

Write-Host ""
if ($failed -gt 0) {
    Write-Host "编译完成，共 $($sourceFiles.Count) 个插件，失败 $failed 个。" -ForegroundColor Red
    exit 1
}

Write-Host "全部编译成功，共 $($sourceFiles.Count) 个插件。" -ForegroundColor Green
exit 0
