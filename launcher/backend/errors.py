class LauncherError(Exception):
    """Expected, user-presentable launcher error."""


class ValidationError(LauncherError):
    pass


class ConfirmationRequired(LauncherError):
    pass


class AlreadyInstalled(ConfirmationRequired):
    """A package of an installed mod: what the package says it is, and the mod that is there (both ModMetadata)."""

    def __init__(self, package, installed):
        self.package, self.installed = package, installed
        super().__init__(f"{installed.name} {installed.version} is already installed; this file is version {package.version}.")

