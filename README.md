# FTP / FTPS Client for Windows

A lightweight, native Windows desktop **FTP and FTPS (SSL/TLS)** client written in C++ using the Windows API. It requires **no external `.dll` libraries** and runs as a single portable executable by leveraging the built-in Windows `curl.exe` utility in the background.

## Features

- **FTP & FTPS Support:** Connect via standard FTP (port `21`) or encrypted FTPS using Explicit TLS (`--ssl-reqd`) and Implicit TLS (port `990`).
- **Dual-Pane File Manager:** Browse local directories on the left and remote server directories on the right.
- **Connection Profiles:** Save, load, and delete multiple server configurations in a portable `profiles.ini` file with basic password obfuscation.
- **File & Folder Management:**
  - Upload (`Send >>`) and download (`<< Download`) files with a single click.
  - Open local files directly in their default Windows application via double-click.
  - Create new local files and folders via the context menu (right-click).
  - Create remote directories (`MKD`) and delete remote files or empty folders (`DELE` / `RMD`).
  - Quick deletion using the `Delete` key with confirmation prompts.
- **Operation Log:** Real-time activity and error log panel at the bottom of the window.
- **Zero Dependencies:** Single `.exe` deployment with no third-party DLLs required.

## Requirements

- **OS:** Windows 10 or Windows 11 (includes built-in `curl.exe`).
- **Compiler (for building from source):** MinGW / GCC (configured for **Code::Blocks** via `FTP.cbp`).

## How to Build

1. Clone or download this repository.
2. Open `FTP.cbp` in **Code::Blocks**.
3. Select the **Release** build target.
4. Click **Build -> Rebuild** (`Ctrl + F11`).
5. The compiled executable will be generated in `bin/Release/FTP.exe`.

## Usage

1. Enter your **Host**, **Port**, **Protocol** (`FTP` or `FTPS`), **Login**, and **Password** (or select a saved profile).
2. *(Optional)* Click **Zapisz profil** to store the credentials locally in `profiles.ini`.
3. Click **Polacz** to connect to the server.
4. Double-click folders to navigate, select files to transfer using **Wyslij >>** or **<< Pobierz**, or right-click inside either pane for additional file operations.

