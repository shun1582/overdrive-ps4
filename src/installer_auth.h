#pragma once
struct InstallerPermissionState { bool storage=false; };
int installerPermissionEnter(InstallerPermissionState&);
int installerPermissionLeave(InstallerPermissionState&);
