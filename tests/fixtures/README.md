# Windows upgrade fixture

`Draw1-v0.6.0-windows-x64-setup.exe` is the preserved v0.6.0 Windows x64 installer used only by the isolated upgrade smoke in GitHub Actions.

SHA-256: `5C21F8A5E0B1B7B8AEA0310ABB56D8751A4889758E239DA69DDF20370C3B32B6`

The fixture is not a customer download. It lets the v0.7.0 job install v0.6.0, upgrade in place, verify v0.7.0 is registered, and remove the test installation on the disposable runner. The preserved v0.6.0 project and release files remain unchanged.
