# 便捷启动脚本：不再需要设置任何 LIBRARY_DB_* 环境变量。
# 数据库连接参数由应用首次运行向导采集并保存在用户配置目录中，之后自动读取。
param(
    [string] $Executable
)

if (-not $Executable) {
    $build = Join-Path $PSScriptRoot "..\build"
    $candidate = Get-ChildItem -Path $build -Filter "Books Management System.exe" -File -Recurse -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1
    if ($candidate) {
        $Executable = $candidate.FullName
    }
}

if (-not $Executable -or -not (Test-Path $Executable)) {
    throw "Application executable not found. Build the project first, or pass -Executable <path>."
}

& $Executable
