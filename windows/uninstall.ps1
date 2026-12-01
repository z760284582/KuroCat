<#
  KuroCat 卸载脚本（Windows 7 SP1 / 8 / 10 / 11）

  默认删除：
    · 正在运行的 KuroCat 进程
    · 程序文件：<脚本所在目录>\KuroCat*.exe 和 %LOCALAPPDATA%\Programs\KuroCat
    · 开始菜单 / 桌面快捷方式
    · 注册表设置：HKCU\Software\KuroCat（外观、快捷键、统计等）
    · 开机自启项：HKCU\...\Run 里的 KuroCat
    · 用户数据：%APPDATA%\KuroCat（导入的皮肤、键盘皮肤、便利贴、计划表、番茄钟、设置）

  参数：
    -Yes         不再询问，直接卸载
    -KeepSkins   保留皮肤与键盘皮肤，只删设置以及便签 / 计划 / 番茄钟数据
    -DryRun      只列出将要删除的内容，不做任何修改
    -Help        显示帮助

  可选环境变量（一般不使用）：
    KUROCAT_DATA_DIR     自定义数据目录，默认 %APPDATA%\KuroCat
    KUROCAT_REG_KEY      自定义注册表子键，默认 HKCU\Software\KuroCat
    KUROCAT_INSTALL_DIR  自定义安装目录，默认 %LOCALAPPDATA%\Programs\KuroCat
#>
param(
    [switch]$Yes,
    [switch]$KeepSkins,
    [switch]$DryRun,
    [switch]$Help
)

$ErrorActionPreference = 'SilentlyContinue'

$here = Split-Path -Parent $MyInvocation.MyCommand.Definition
if (-not $here) { $here = (Get-Location).Path }

if ($env:KUROCAT_DATA_DIR)    { $data = $env:KUROCAT_DATA_DIR }       else { $data = Join-Path $env:APPDATA 'KuroCat' }
if ($env:KUROCAT_REG_KEY)     { $regSub = $env:KUROCAT_REG_KEY }      else { $regSub = 'Software\KuroCat' }
if ($env:KUROCAT_INSTALL_DIR) { $installDir = $env:KUROCAT_INSTALL_DIR } else { $installDir = Join-Path $env:LOCALAPPDATA 'Programs\KuroCat' }

$regPath  = "HKCU:\$regSub"
$runPath  = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$runName  = 'KuroCat'
$exeGlob  = 'KuroCat*.exe'
$startMenu = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs'
$lnks = @(
    (Join-Path $startMenu 'KuroCat.lnk'),
    (Join-Path $startMenu '卸载 KuroCat.lnk'),
    (Join-Path ([Environment]::GetFolderPath('Desktop')) 'KuroCat.lnk')
)

function Show-Usage {
    Write-Host ""
    Write-Host "  用法：uninstall.bat [/y] [/keep-skins] [/n]" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "    /y            不再询问，直接卸载"
    Write-Host "    /keep-skins   保留皮肤与键盘皮肤，只删设置和便签 / 计划 / 番茄钟数据"
    Write-Host "    /n            只列出将要删除的内容，不真的删除"
    Write-Host ""
    Write-Host "  默认删除：程序文件、开始菜单 / 桌面快捷方式、注册表设置、开机自启项、" -ForegroundColor DarkGray
    Write-Host "            %APPDATA%\KuroCat 全部数据。" -ForegroundColor DarkGray
    Write-Host ""
}

if ($Help) { Show-Usage; exit 0 }

$exes = @(Get-ChildItem -LiteralPath $here -Filter $exeGlob -ErrorAction SilentlyContinue)
$instExes = @(Get-ChildItem -LiteralPath $installDir -Filter $exeGlob -ErrorAction SilentlyContinue)
$exePaths = @()
foreach ($f2 in ($exes + $instExes)) { if ($exePaths -notcontains $f2.FullName) { $exePaths += $f2.FullName } }
$procs = @(Get-Process -Name 'KuroCat*' -ErrorAction SilentlyContinue)
$hasData = Test-Path -LiteralPath $data
$hasReg = Test-Path -LiteralPath $regPath
$hasInstall = Test-Path -LiteralPath $installDir
$hasRun = $false
if (Test-Path -LiteralPath $runPath) {
    if (Get-ItemProperty -LiteralPath $runPath -Name $runName -ErrorAction SilentlyContinue) { $hasRun = $true }
}
$workbenchJson = Join-Path $data 'workbench.json'
$hasWorkbench = Test-Path -LiteralPath $workbenchJson
$liveLnks = @()
foreach ($l in $lnks) { if (Test-Path -LiteralPath $l) { $liveLnks += $l } }

# 用户在设置里改过皮肤目录的话，那个目录不属于 %APPDATA%，卸载时不会动它（要提前读，因为马上要删注册表）
$customSkins = ''
if ($hasReg) {
    $regSkins = Get-ItemProperty -LiteralPath $regPath -Name 'CustomSkinsDir' -ErrorAction SilentlyContinue
    if ($regSkins) { if ($regSkins.CustomSkinsDir) { $customSkins = [string]$regSkins.CustomSkinsDir } }
}

Write-Host ""
Write-Host "  KuroCat 卸载程序" -ForegroundColor Cyan
Write-Host "  ============================================================"
if ($procs.Count -gt 0) { Write-Host ("  进程：" + (($procs | ForEach-Object { $_.Id.ToString() }) -join ', ')) -ForegroundColor DarkGray }
foreach ($p in $exePaths) { Write-Host ("  程序：" + $p) -ForegroundColor DarkGray }
foreach ($l in $liveLnks) { Write-Host ("  快捷方式：" + $l) -ForegroundColor DarkGray }
if ($hasReg) { Write-Host ("  注册表：" + $regPath) -ForegroundColor DarkGray }
if ($hasRun) { Write-Host ("  自启项：" + $runPath + " 的 " + $runName) -ForegroundColor DarkGray }
if ($KeepSkins) {
    if ($hasWorkbench) { Write-Host ("  数据：" + $workbenchJson + "（皮肤会保留）") -ForegroundColor DarkGray }
    else { Write-Host "  数据：没有便签 / 计划数据需要删除（皮肤会保留）" -ForegroundColor DarkGray }
} else {
    if ($hasData) { Write-Host ("  数据：" + $data) -ForegroundColor DarkGray }
}
if ($customSkins -and (Test-Path -LiteralPath $customSkins)) {
    Write-Host ("  自定义皮肤目录（保留不删）：" + $customSkins) -ForegroundColor DarkGray
}
Write-Host "  ============================================================"
Write-Host ""

if ($DryRun) {
    Write-Host "  [dry-run] 以上内容只是预览，没有做任何修改。" -ForegroundColor Yellow
    Write-Host ""
    exit 0
}

if (-not $Yes) {
    $ans = Read-Host "  确认卸载？输入 y 回车继续，其它任意输入取消"
    if ($ans -ne 'y' -and $ans -ne 'Y') {
        Write-Host ""
        Write-Host "  已取消，没有做任何修改。" -ForegroundColor Yellow
        Write-Host ""
        exit 0
    }
}

# 1. 关掉正在运行的 KuroCat（新版本可能叫 KuroCat-Windows-x64.exe，所以用通配）
if ($procs.Count -gt 0) {
    Write-Host "  [1/5] 关闭正在运行的 KuroCat..."
    $procs | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 900
} else {
    Write-Host "  [1/5] 没有正在运行的 KuroCat。"
}

# 2. 删除程序文件
Write-Host "  [2/5] 删除程序文件..."
$failed = @()
foreach ($p in $exePaths) {
    Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $p) { $failed += $p }
}
if ($failed.Count -gt 0) {
    Write-Host ""
    Write-Host ("  [失败] 没能删除：" + ($failed -join ', ')) -ForegroundColor Red
    Write-Host "         程序可能还在运行，或需要管理员权限。" -ForegroundColor Red
    Write-Host "         请先在托盘图标里右键「退出 KuroCat」，再右键本脚本选择「以管理员身份运行」。" -ForegroundColor Red
    Write-Host ""
    exit 1
}

# 3. 删除快捷方式
Write-Host "  [3/5] 删除快捷方式..."
foreach ($l in $liveLnks) { Remove-Item -LiteralPath $l -Force -ErrorAction SilentlyContinue }

# 4. 清理注册表与开机自启
Write-Host "  [4/5] 清理注册表设置与开机自启..."
Remove-Item -LiteralPath $regPath -Recurse -Force -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath $runPath) {
    Remove-ItemProperty -LiteralPath $runPath -Name $runName -ErrorAction SilentlyContinue
}

# 5. 清理用户数据
if ($KeepSkins) {
    Write-Host "  [5/5] 删除便签 / 计划 / 番茄钟数据（皮肤保留）..."
    if ($hasWorkbench) { Remove-Item -LiteralPath $workbenchJson -Force -ErrorAction SilentlyContinue }
} else {
    Write-Host "  [5/5] 删除用户数据..."
    if ($hasData) { Remove-Item -LiteralPath $data -Recurse -Force -ErrorAction SilentlyContinue }
}

# 安装目录：脚本自己就在里面，所以要等本进程退出后再删
$needWipeDir = $false
if ($hasInstall -and (Test-Path -LiteralPath $installDir)) { $needWipeDir = $true }
if ($needWipeDir) {
    $cmd = 'cmd.exe'
    $cmdPath = Join-Path $env:SystemRoot ('System32\' + $cmd)
    $args = '/c ping -n 3 127.0.0.1 >nul & rmdir /s /q "' + $installDir + '"'
    Start-Process -FilePath $cmdPath -ArgumentList $args -WindowStyle Hidden
}

Write-Host ""
if ((Test-Path -LiteralPath $data) -and -not $KeepSkins) {
    Write-Host ("  [提示] 部分文件没能删除，可手动删除：" + $data) -ForegroundColor Yellow
}
Write-Host "  [完成] KuroCat 已卸载。" -ForegroundColor Green
if ($KeepSkins -and (Test-Path -LiteralPath $data)) {
    Write-Host ("         皮肤与键盘皮肤仍保留在：" + $data) -ForegroundColor DarkGray
}
if ($customSkins -and (Test-Path -LiteralPath $customSkins)) {
    Write-Host ("         自定义皮肤目录也保留着：" + $customSkins) -ForegroundColor DarkGray
}
if ($needWipeDir) {
    Write-Host ("         安装目录会在几秒后自动清理：" + $installDir) -ForegroundColor DarkGray
}
Write-Host "         本脚本可以直接删除。" -ForegroundColor DarkGray
Write-Host ""
exit 0