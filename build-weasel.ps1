<#
.SYNOPSIS
  构建 Weasel（x64 + Win32）并生成 NSIS 安装包。

.DESCRIPTION
  按项目构建规范同时构建 x64 与 Win32 两个平台，再调用 NSIS 生成安装包。
  版本号计算与 build.bat 保持一致：非 release 构建时 PRODUCT_VERSION 为
  WEASEL_VERSION.WEASEL_BUILD.短哈希，release 构建时为 WEASEL_VERSION.WEASEL_BUILD。

.PARAMETER Configuration
  构建配置，默认 Release。

.PARAMETER Rebuild
  使用 /t:Rebuild 全量重建，默认增量构建。

.PARAMETER ReleaseBuild
  对应 build.bat 的 RELEASE_BUILD，PRODUCT_VERSION 不带提交短哈希。

.PARAMETER NoInstaller
  只构建，不生成 NSIS 安装包。

.PARAMETER Platforms
  构建平台列表，默认 x64 与 Win32。
#>
[CmdletBinding()]
param(
  [ValidateSet('Release', 'Debug')]
  [string]$Configuration = 'Release',
  [switch]$Rebuild,
  [switch]$ReleaseBuild,
  [switch]$NoInstaller,
  [string[]]$Platforms = @('x64', 'Win32')
)

$ErrorActionPreference = 'Stop'
$repoRoot = $PSScriptRoot
Set-Location $repoRoot

function Fail([string]$message) {
  Write-Host "build-weasel: $message" -ForegroundColor Red
  exit 1
}

# 调用批处理并把其环境变量导入当前进程
function Import-BatchEnvironment([string]$batchFile, [string]$arguments = '') {
  if (-not (Test-Path -LiteralPath $batchFile)) {
    Fail "批处理不存在：$batchFile"
  }
  $command = "call `"$batchFile`" $arguments >nul 2>&1 && set"
  $lines = & cmd.exe /c $command
  if ($LASTEXITCODE -ne 0) {
    Fail "执行批处理失败：$batchFile"
  }
  foreach ($line in $lines) {
    $index = $line.IndexOf('=')
    if ($index -gt 0) {
      [Environment]::SetEnvironmentVariable(
        $line.Substring(0, $index), $line.Substring($index + 1), 'Process')
    }
  }
}

# 1. 导入项目环境（BOOST_ROOT 等）
$envBat = Join-Path $repoRoot 'env.bat'
if (Test-Path -LiteralPath $envBat) {
  Import-BatchEnvironment $envBat
}
if (-not $env:BOOST_ROOT) {
  Fail '未找到 BOOST_ROOT，请检查 env.bat 或环境变量设置。'
}

# 2. 查找 Visual Studio 并导入 x64 开发者环境
$vsPath = $null
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path -LiteralPath $vswhere) {
  $vsPath = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild `
    -property installationPath 2>$null | Select-Object -First 1
}
if (-not $vsPath) {
  $candidates = @(
    'E:\Microsoft Visual Studio\18\Community',
    (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\18\Community'),
    (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\18\Community')
  )
  foreach ($candidate in $candidates) {
    if ($candidate -and (Test-Path -LiteralPath (Join-Path $candidate 'Common7\Tools\VsDevCmd.bat'))) {
      $vsPath = $candidate
      break
    }
  }
}
if (-not $vsPath) {
  Fail '未找到 Visual Studio，请先安装或设置 vswhere。'
}
$vsDevCmd = Join-Path $vsPath 'Common7\Tools\VsDevCmd.bat'
Import-BatchEnvironment $vsDevCmd '-arch=x64 -host_arch=x64'

$msbuild = Join-Path $vsPath 'MSBuild\Current\Bin\amd64\MSBuild.exe'
if (-not (Test-Path -LiteralPath $msbuild)) {
  $msbuild = Join-Path $vsPath 'MSBuild\Current\Bin\MSBuild.exe'
}
if (-not (Test-Path -LiteralPath $msbuild)) {
  Fail "未找到 MSBuild：$msbuild"
}

# RC 编译需要 afxres.h/atlres.h 存根（本机未安装 MFC/ATL）
$rcStub = Join-Path $repoRoot 'output\rc-stub'
if (Test-Path -LiteralPath $rcStub) {
  $env:INCLUDE = "$rcStub;$env:INCLUDE"
}

# 3. 计算版本号（与 build.bat 逻辑一致）
$versionMajor = if ($env:VERSION_MAJOR) { $env:VERSION_MAJOR } else { '0' }
$versionMinor = if ($env:VERSION_MINOR) { $env:VERSION_MINOR } else { '18' }
$versionPatch = if ($env:VERSION_PATCH) { $env:VERSION_PATCH } else { '0' }
$weaselVersion = if ($env:WEASEL_VERSION) { $env:WEASEL_VERSION } else { "$versionMajor.$versionMinor.$versionPatch" }
$weaselBuild = if ($env:WEASEL_BUILD) { $env:WEASEL_BUILD } else { '0' }
$productVersion = "$weaselVersion.$weaselBuild"
$isReleaseBuild = $ReleaseBuild.IsPresent -or [bool]$env:RELEASE_BUILD
if (-not $isReleaseBuild -and (Get-Command git -ErrorAction SilentlyContinue)) {
  $lastTag = (& git tag --sort=-creatordate) |
    Where-Object { $_ -match [regex]::Escape($weaselVersion) } |
    Select-Object -First 1
  if ($lastTag) {
    $weaselBuild = (& git rev-list "$lastTag..HEAD" --count).Trim()
    $shortHash = (& git rev-parse --short HEAD).Trim()
    $productVersion = "$weaselVersion.$weaselBuild.$shortHash"
  }
}
$fileVersion = if ($env:FILE_VERSION) { $env:FILE_VERSION } else { "$weaselVersion.$weaselBuild" }

# 4. 生成 weasel.props（保留现有 PLATFORM_TOOLSET，缺失时回退 build.bat 默认 v142）
$propsPath = Join-Path $repoRoot 'weasel.props'
$existingToolset = $null
if (Test-Path -LiteralPath $propsPath) {
  $rawProps = Get-Content -LiteralPath $propsPath -Raw -Encoding UTF8
  if ($rawProps -match '<PLATFORM_TOOLSET>([^<]*)</PLATFORM_TOOLSET>') {
    $existingToolset = $Matches[1]
  }
}
if (-not $env:PLATFORM_TOOLSET) {
  $env:PLATFORM_TOOLSET = if ($existingToolset) { $existingToolset } else { 'v142' }
}
$env:VERSION_MAJOR = $versionMajor
$env:VERSION_MINOR = $versionMinor
$env:VERSION_PATCH = $versionPatch
$env:PRODUCT_VERSION = $productVersion
$env:FILE_VERSION = $fileVersion
$cscript = Join-Path $env:SystemRoot 'System32\cscript.exe'
& $cscript //nologo (Join-Path $repoRoot 'render.js') 'weasel.props' `
  BOOST_ROOT PLATFORM_TOOLSET VERSION_MAJOR VERSION_MINOR VERSION_PATCH `
  PRODUCT_VERSION FILE_VERSION | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $propsPath)) {
  Fail '生成 weasel.props 失败。'
}

# 5. 构建前退出 output 下的 WeaselServer，避免占用输出文件
$devServer = Join-Path $repoRoot 'output\WeaselServer.exe'
if (Test-Path -LiteralPath $devServer) {
  & $devServer /q 2>$null | Out-Null
}

Write-Host "版本：WEASEL_VERSION=$weaselVersion WEASEL_BUILD=$weaselBuild PRODUCT_VERSION=$productVersion"
$buildTarget = if ($Rebuild) { 'Rebuild' } else { 'Build' }
foreach ($platform in $Platforms) {
  Write-Host "== 构建 $Configuration|$platform =="
  & $msbuild 'weasel.sln' "/t:$buildTarget" "/p:Configuration=$Configuration" `
    "/p:Platform=$platform" /m /nologo /v:minimal
  if ($LASTEXITCODE -ne 0) {
    Fail "MSBuild 构建 $platform 失败（退出码 $LASTEXITCODE）。"
  }
}

# 6. 生成 NSIS 安装包
if (-not $NoInstaller) {
  $makensis = $null
  if ($env:MAKENSIS -and (Test-Path -LiteralPath $env:MAKENSIS)) {
    $makensis = $env:MAKENSIS
  }
  if (-not $makensis) {
    $candidates = @()
    if (${env:ProgramFiles(x86)}) {
      $candidates += (Join-Path ${env:ProgramFiles(x86)} 'NSIS\Bin\makensis.exe')
    }
    $candidates += (Join-Path $repoRoot 'output\nsis-3.10\nsis-3.10\makensis.exe')
    $candidates += (Join-Path $repoRoot 'output\nsis-3.08\nsis-3.08\makensis.exe')
    $cmd = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($cmd) { $candidates += $cmd.Source }
    foreach ($candidate in $candidates) {
      if ($candidate -and (Test-Path -LiteralPath $candidate)) {
        $makensis = $candidate
        break
      }
    }
  }
  if (-not $makensis) {
    Fail '未找到 makensis.exe，请安装 NSIS 或设置环境变量 MAKENSIS。'
  }

  Write-Host "== 生成 NSIS 安装包（$makensis） =="
  & $makensis "/DWEASEL_VERSION=$weaselVersion" "/DWEASEL_BUILD=$weaselBuild" `
    "/DPRODUCT_VERSION=$productVersion" 'output\install.nsi'
  if ($LASTEXITCODE -ne 0) {
    Fail "makensis 打包失败（退出码 $LASTEXITCODE）。"
  }

  $installer = Join-Path $repoRoot "output\archives\weasel-$productVersion-installer.exe"
  if (-not (Test-Path -LiteralPath $installer)) {
    Fail "未找到安装包：$installer"
  }
  Write-Host "安装包：$installer"
}

Write-Host 'build-weasel: 完成。'
exit 0
