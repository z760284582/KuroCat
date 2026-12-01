<#
  KuroCat 安装脚本（Windows，免管理员权限，只装给当前用户）

  做的事：
    · 把 KuroCat.exe 复制到 %LOCALAPPDATA%\Programs\KuroCat
    · 在「开始菜单」建快捷方式（KuroCat / 卸载 KuroCat）
    · 可选：桌面快捷方式、开机自启
    · 安装完直接启动（可关闭）

  参数：
    -Desktop     额外创建桌面快捷方式
    -Autostart   写入开机自启（HKCU\...\Run\KuroCat）
    -NoLaunch    安装后不自动启动
    -NoShortcut  不创建任何快捷方式（便携安装）
    -DryRun      只显示将要做什么
    -Help        帮助

  可选环境变量（一般不用）：
    KUROCAT_INSTALL_DIR  自定义安装目录，默认 %LOCALAPPDATA%\Programs\KuroCat
#>
param(
    [switch]$Desktop,
    [switch]$Autostart,
    [switch]$NoLaunch,
    [switch]$NoShortcut,
    [switch]$DryRun,
    [switch]$Help
)

$ErrorActionPreference = 'SilentlyContinue'

$here = Split-Path -Parent $MyInvocation.MyCommand.Definition
if (-not $here) { $here = (Get-Location).Path }

if ($env:KUROCAT_INSTALL_DIR) { $installDir = $env:KUROCAT_INSTALL_DIR } else { $installDir = Join-Path $env:LOCALAPPDATA 'Programs\KuroCat' }
$startMenu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
$lnk       = Join-Path $startMenu 'KuroCat.lnk'
$lnkUninst = Join-Path $startMenu '卸载 KuroCat.lnk'
$deskLnk   = Join-Path ([Environment]::GetFolderPath('Desktop')) 'KuroCat.lnk'
$runPath   = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'

function Show-Usage {
    Write-Host ""
    Write-Host "  用法：install.bat [/desktop] [/autostart] [/nolaunch] [/noshortcut] [/n]" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "    /desktop     额外建一个桌面快捷方式"
    Write-Host "    /autostart   写入开机自启"
    Write-Host "    /nolaunch    安装后不自动启动"
    Write-Host "    /noshortcut  不创建快捷方式（便携安装）"
    Write-Host "    /n           只预览，不真的安装"
    Write-Host ""
    Write-Host "  默认安装到：%LOCALAPPDATA%\Programs\KuroCat，不需要管理员权限。" -ForegroundColor DarkGray
    Write-Host ""
}

if ($Help) { Show-Usage; exit 0 }

$srcExe = Join-Path $here 'KuroCat.exe'
$dstExe = Join-Path $installDir 'KuroCat.exe'

Write-Host ""
Write-Host "  KuroCat 安装程序" -ForegroundColor Cyan
Write-Host "  ============================================================"
Write-Host ("  源程序：" + $srcExe)
Write-Host ("  安装到：" + $installDir)
if (-not $NoShortcut) { Write-Host ("  快捷方式：" + $lnk) }
if ($Desktop -and -not $NoShortcut) { Write-Host ("  桌面图标：" + $deskLnk) }
if ($Autostart) { Write-Host "  开机自启：开启" }
Write-Host "  ============================================================"
Write-Host ""

if ($DryRun) {
    Write-Host "  [dry-run] 以上只是预览，没有做任何修改。" -ForegroundColor Yellow
    Write-Host ""
    exit 0
}

if (-not (Test-Path -LiteralPath $srcExe)) {
    Write-Host "  没有找到 KuroCat.exe，先编译一下……" -ForegroundColor Yellow
    $buildBat = Join-Path $here 'build.bat'
    if (Test-Path -LiteralPath $buildBat) {
        Push-Location $here
        & cmd /c "build.bat"
        Pop-Location
    }
    if (-not (Test-Path -LiteralPath $srcExe)) {
        Write-Host ""
        Write-Host "  [失败] 还是没找到 KuroCat.exe。" -ForegroundColor Red
        Write-Host "         请先在本目录运行 build.bat 编译，或把 exe 放到本脚本旁边。" -ForegroundColor Red
        Write-Host ""
        exit 1
    }
}

# 1. 关掉正在运行的 KuroCat（老版本可能叫 KuroCat-Windows-x64.exe）
Write-Host "  [1/4] 关闭正在运行的 KuroCat..."
$procs = @(Get-Process -Name 'KuroCat*' -ErrorAction SilentlyContinue)
if ($procs.Count -gt 0) {
    $procs | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 900
}

# 2. 复制程序文件（exe + 卸载脚本）
Write-Host "  [2/4] 复制程序文件..."
New-Item -ItemType Directory -Force -Path $installDir | Out-Null
Copy-Item -LiteralPath $srcExe -Destination $dstExe -Force
foreach ($f in @('uninstall.bat', 'uninstall.ps1')) {
    $p = Join-Path $here $f
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination (Join-Path $installDir $f) -Force }
}
if (-not (Test-Path -LiteralPath $dstExe)) {
    Write-Host ""
    Write-Host "  [失败] 复制失败，可能没有写入权限。" -ForegroundColor Red
    Write-Host ""
    exit 1
}

# 3. 快捷方式
if (-not $NoShortcut) {
    Write-Host "  [3/4] 创建快捷方式..."
    $ws = New-Object -ComObject WScript.Shell
    if ($ws) {
        $sc = $ws.CreateShortcut($lnk)
        $sc.TargetPath = $dstExe
        $sc.WorkingDirectory = $installDir
        $sc.IconLocation = "$dstExe,0"
        $sc.Description = 'KuroCat 桌面萌猫'
        $sc.Save()

        $uninstBat = Join-Path $installDir 'uninstall.bat'
        if (Test-Path -LiteralPath $uninstBat) {
            $su = $ws.CreateShortcut($lnkUninst)
            $su.TargetPath = $uninstBat
            $su.WorkingDirectory = $installDir
            $su.Description = '卸载 KuroCat'
            $su.Save()
        }
        if ($Desktop) {
            $sd = $ws.CreateShortcut($deskLnk)
            $sd.TargetPath = $dstExe
            $sd.WorkingDirectory = $installDir
            $sd.IconLocation = "$dstExe,0"
            $sd.Description = 'KuroCat 桌面萌猫'
            $sd.Save()
        }
    }
} else {
    Write-Host "  [3/4] 跳过快捷方式（便携安装）。"
}

# 4. 开机自启 + 启动
if ($Autostart) {
    Write-Host "  [4/4] 写入开机自启..."
    New-Item -Path $runPath -Force | Out-Null
    Set-ItemProperty -Path $runPath -Name 'KuroCat' -Value ('"' + $dstExe + '"')
} else {
    Write-Host "  [4/4] 未开启开机自启（可在小猫右键菜单里打开）。"
}

Write-Host ""
Write-Host "  [完成] KuroCat 已安装。" -ForegroundColor Green
Write-Host ("         程序：" + $dstExe) -ForegroundColor DarkGray
if (-not $NoShortcut) { Write-Host "         开始菜单里可以搜索 KuroCat 打开。" -ForegroundColor DarkGray }
Write-Host ("         卸载：运行 " + (Join-Path $installDir 'uninstall.bat')) -ForegroundColor DarkGray
Write-Host ""

if (-not $NoLaunch) {
    Start-Process -FilePath $dstExe
    Write-Host "  已启动 KuroCat（右下角托盘 + 桌面小猫）。" -ForegroundColor Green
    Write-Host ""
}
exit 0
