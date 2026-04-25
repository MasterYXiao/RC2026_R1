#Requires -Version 7.0

<#
.SYNOPSIS
    Get current system date for file header comments.

.DESCRIPTION
    Returns the current system date in the format required for RSCF_A
    project file headers (YYYY-MM-DD).

.EXAMPLE
    .\get_system_time.ps1
    Returns: 2025-02-11
#>

[CmdletBinding()]
param()

# Get current date in required format
$currentDate = Get-Date -Format "yyyy-MM-dd"

# Output the date
Write-Output $currentDate

# Also display additional formats for reference
Write-Host "Current Date: $currentDate" -ForegroundColor Green
Write-Host "Version Format: V$(Get-Date -Format 'yyyyMMdd').1" -ForegroundColor Gray
