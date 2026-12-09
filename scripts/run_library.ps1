$connectionVariables = @(
    "LIBRARY_DB_HOST",
    "LIBRARY_DB_PORT",
    "LIBRARY_DB_NAME",
    "LIBRARY_DB_USER",
    "LIBRARY_DB_PASSWORD"
)

foreach ($name in $connectionVariables) {
    $value = [Environment]::GetEnvironmentVariable($name, "Process")
    if ([string]::IsNullOrEmpty($value)) {
        $value = [Environment]::GetEnvironmentVariable($name, "User")
    }
    if ([string]::IsNullOrEmpty($value)) {
        throw "Missing user environment variable: $name"
    }
    Set-Item -Path "Env:$name" -Value $value
}

$application = Join-Path $PSScriptRoot "..\build\Books Management System.exe"
if (-not (Test-Path $application)) {
    throw "Application executable not found: $application. Build the project first."
}

& $application
