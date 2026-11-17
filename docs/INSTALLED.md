# Installed tools and downloads

Everything installed for this project, so it can be removed cleanly later. Claude adds an entry after each
install (see CLAUDE.md section 8b).

| Name | Version | Date | Size | Location(s) | How to uninstall / clean up |
|---|---|---|---|---|---|
| jsonschema (+ deps: jsonschema-specifications, referencing, rpds-py) | 4.26.0 | 2026-11-17 | ~0.5 MB | Python 3.11 user site-packages: `C:\Users\tamas\AppData\Local\Packages\PythonSoftwareFoundation.Python.3.11_qbz5n2kfra8p0\LocalCache\local-packages\Python311\site-packages` | `python -m pip uninstall jsonschema jsonschema-specifications referencing rpds-py` |
| CMake (portable zip, not an installer) | 4.5.0 | 2026-11-17 | 53 MB download, ~160 MB extracted | `D:\dev\tools\cmake\` (self-contained; not on PATH, not in registry) | Delete the folder `D:\dev\tools\cmake`. Nothing else to clean up. |

Note: the C++ compiler (MSVC `cl.exe` 14.51) and Windows SDK 10.0.26100 were already installed with Visual Studio 18 Community at `C:\Program Files\Microsoft Visual Studio\18\Community\`; not installed by us, so not removed by us.
