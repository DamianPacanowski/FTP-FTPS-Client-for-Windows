FTP Client - Installer with update functionality (for client version 1.0.1 and later)

Extract the 'Installer' directory next to 'main.cpp' in the FTP client project.
Replace the existing installer files. Do not modify the client code or 'ftp_version.h'.
Reopen 'FTP_Setup.cbp' (ensure 'version' and 'comctl32' libraries are included).
Build the client in 'Release' mode first, then select 'Build > Rebuild' for the installer.
Output: 'Installer\bin\Release\FTP_Setup.exe'.

The installer compares 'VERSIONINFO' values ​​(all four components).
If the application is missing: proceed with installation. If an older version is found: prompt for an update.
If the version is identical: prompt for reinstallation.
If the version is newer or unknown: display a warning (default response: NO).
If confirmed, only 'FTP.exe' is replaced.
The installer does not modify 'profiles.ini', 'settings.ini', or language files.
Before reverting to an older version, it is recommended to back up this data,
as the client itself may modify the data upon startup.
The version of the embedded EXE must match the shared 'ftp_version.h' header.
The installer checks for the 'FTP.exe' process and file locks; please close the FTP client before installation.
The new EXE is written to a temporary file, verified, and then moved
to the target destination—it is not overwritten via direct write.
A desktop shortcut is recreated if it is missing.

Tests: fresh installation, update, reinstallation, declining/accepting
a downgrade, handling a running client instance, and data preservation.
Test downgrades using a copy of your data. No Windows-based compilation has been performed. The installer language is automatically selected based on the primary Windows display language (GetUserPreferredUILanguages, MUI_LANGUAGE_NAME). For example: de-DE -> de-DE.lang -> de.lang -> en.lang. Incomplete files are ignored.
To add a language: copy `en.lang` (e.g., to `de.lang`) and translate all values; keep the keys and the tags `{version}`, `{installed}`, `{path}`, and `{code}` intact. Save the file using UTF-8 encoding. The filename must match the corresponding Windows language tag (e.g., `de`, `fr`, `pt-BR`, `zh-Hant`). Do not modify `setup.cpp` or `setup.rc`.
Perform a "Rebuild" of the installer. The `generate_languages.cmd` script is executed by the project prior to compilation; it regenerates `languages.generated.rc` based on all existing `*.lang` files. Do not manually edit the generated file.
The English `en.lang` file serves as a mandatory fallback language. There is no language selection dialog.
The installer does not require language files to be present on the disk at runtime.
Dialog buttons are translated using the installer's internal resources (`TaskDialogIndirect`).
If `TaskDialogIndirect` fails, a fallback `MessageBoxW` is used, which may display system-default button labels.
The language and settings of the FTP client remain unchanged.
Windows-based compilation and the execution of the `.cmd` script on Windows have not been tested.

Poprawka windres: identyfikatory FTP_LANG_* bez cudzyslowow; myslniki
w kodach jezykow sa zamieniane na podkreslenia tylko w nazwach zasobow.
Nazwy plikow pozostaja bez zmian (np. pt-BR.lang).
