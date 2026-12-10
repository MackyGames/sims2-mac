# Win32/COM shim inventory of Sims2EP9.exe (rld-s2mg)

Date: 2026-12-02. Read-only: no code was edited, nothing was committed and the game was not launched.

- **Code evaluated:** integ-s2e `4022351` (worktree `preparar`) + `shims-lote-s2` `553e293` with its uncommitted working tree (worktree `shims`) for `win32_vfs.cpp`, `x86_shims_kernel.cpp` and `x86_shims_win32_wnd.cpp`. The line numbers of those three files are the ones in `shims`; the rest, the ones in `preparar`. With repeated registrations the last one wins (order of `x86_hybrid.cpp:1157-1169`).
- **Runs?:** `yes (n/m)` = n of the m call sites (`call/jmp/push/mov [IAT]`, byte search across the whole PE) are in the coverage (OR of the local one and the seeded one). A covered `mov reg,[IAT]` counts as running. The SecuROM sections have no IAT sites of their own. `no` does not prove it never runs: the coverage does not include the whole game.
- **Classes:** FAITHFUL / PARTIAL / STUB as per the assignment. "FAITHFUL" is for the arguments the game uses, not for the whole API.
- **Priority:** A = affects playing or saving (or a path that already runs); B = possible path; C = irrelevant on Mac or unused; — = FAITHFUL.
- Keyboard, cursor and volume stay out of the batches (other active branches) but are classified. Nothing in SecuROM is touched.
- "Confirmed" = disassembly and coverage; the rest is analysis of the code and of the documented API.

## Summary

| Group | FAITHFUL | PARTIAL | STUB | Total |
|---|---|---|---|---|
| Static imports | 146 | 94 | 141 | 381 |
| GetProcAddress with a shim | 17 | 21 | 6 | (+11 rows without a shim, NULL on purpose) |
| COM (interfaces) | 4 | 5 | 3 | 12 |

Priorities of the static imports: A 13, B 121, C 101; the rest FAITHFUL. GetProcAddress A: 5.

### The most important (A), confirmed

1. **`Fls*` is global, not per thread** (`x86_shims_kernel.cpp:1119-1135`). The game's static CRT picks Fls if it exists (`0xe63be8`) and stores `_tiddata` there: all threads share errno, the current exception, strtok and locale; when a thread ends, the others' pointer is freed. `_getptd` is the most called function (70 M per session). The TEB already has per-thread `TlsSlots`: it is enough to use them and call the callback when the thread dies.
2. **Fake file dates** (`FileTimeToSystemTime` fixed at 2026-01-01, `FileTimeToLocalFileTime` without a time zone). The game reads dates through `_stat` (`0x10afcf5`, runs via `0x41f0b7` → `0x73d8b0`) and compares them with the one saved at `0x73ff80`: a changed package, thumbnail or snapshot never looks changed. `GetVolumeInformationA` already answers NTFS and the `FindFirstFile` mtime is real.
3. **The language is not installed in the CRT** (`EnumSystemLocalesA` does not call the callback): the game's `setlocale` (`0x10c61d4`, on every launch) fails and sorting, currency, numbers and dates stay in "C". To fix it, `GetLocaleInfoA/W`, `IsValidLocale`, `CompareString*`, `GetDateFormatA`/`GetTimeFormatA` go together. Careful: with LC_NUMERIC in Spanish `%f` writes a comma, same as on Windows; D3DX protects itself by saving and restoring the locale (`0xd96f00`).
4. **`GetFileType` always CHAR**: STLport (`0xe56560`) thinks no file is regular (no mapping, size and `in_avail` 0). Fixing it activates the `CreateFileMapping`/`MapViewOfFile` path from `shims-lote-s2`: integrate that branch first.
5. **`FlushFileBuffers` does not flush** the VFS stdio buffer (`0x41e6eb`, runs): saved data is lost if the game dies.
6. **`MoveWindow` does not send `WM_SIZE`/`WM_MOVE`** (runs at `0x695391`; the wndproc `0x6973d0` handles them). Affects resolution changes.
7. **`TrackMouseEvent` never sends `WM_MOUSELEAVE`** (runs at `0x694fbe`; the handler `0x695450` is at 0 in the coverage): the game never learns that the pointer left the window.
8. **`SystemParametersInfoA`** does not fill the mouse wheel value (`SPI_GETWHEELSCROLLLINES`): the game uses 1 line instead of 3.


## 1. Static imports (381)

### ADVAPI32.dll (21)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| AccessCheck | STUB | Always grants; correct for the game (admin = yes) and there is no security model on Mac | yes (1/1) | startup: is it administrator? (0xee2605) | x86_shims_win32_ui.cpp:653 | C |
| AddAccessAllowedAce | STUB | TRUE without writing the ACE; only feeds AccessCheck | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:706 | C |
| AllocateAndInitializeSid | PARTIAL | Reserves 32 bytes without filling the SID; only feeds AccessCheck | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:685 | C |
| DuplicateToken | STUB | Fixed handle 0x403 | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:638 | C |
| FreeSid | STUB | Does not free (32-byte leak, once) | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:692 | C |
| GetLengthSid | STUB | Constant 12 | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:695 | C |
| GetUserNameA | PARTIAL | Fixed "macky"; does not check the size or return ERROR_INSUFFICIENT_BUFFER (the game passes 512) | yes (1/1) | identity (0xeb8bab) | x86_shims_win32_ui.cpp:2189 | C |
| InitializeAcl | STUB | TRUE without writing the ACL | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:701 | C |
| InitializeSecurityDescriptor | STUB | TRUE without writing the descriptor | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:614 | C |
| IsValidSecurityDescriptor | STUB | Always TRUE | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:698 | C |
| OpenProcessToken | STUB | Fixed handle 0x401 | no (0/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:624 | C |
| OpenThreadToken | STUB | Fixed handle 0x402 (on Windows a thread without impersonation gives ERROR_NO_TOKEN and the game falls back to OpenProcessToken; the final result is the same) | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:631 | C |
| RegCloseKey | FAITHFUL | — | yes (8/18) | registry | x86_shims_win32_ui.cpp:2162 | — |
| RegCreateKeyExA | PARTIAL | HKCR does not persist across sessions (HKCU does); irrelevant on Mac | yes (3/4) | registry (.Sims2Pack association under HKCR; HKCU not running) | x86_shims_win32_ui.cpp:2038 | C |
| RegOpenKeyA | FAITHFUL | — | yes (1/2) | registry | x86_shims_win32_ui.cpp:2029 | — |
| RegOpenKeyExA | FAITHFUL | — | yes (9/11) | registry | x86_shims_win32_ui.cpp:2009 | — |
| RegQueryValueExA | FAITHFUL | — | yes (7/16) | registry | x86_shims_win32_ui.cpp:2083 | — |
| RegSetValueExA | PARTIAL | Silently truncates above 64 KB; the game writes short values | yes (1/3) | registry | x86_shims_win32_ui.cpp:2134 | C |
| SetSecurityDescriptorDacl | STUB | TRUE without doing anything | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:619 | C |
| SetSecurityDescriptorGroup | STUB | TRUE without doing anything | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:711 | C |
| SetSecurityDescriptorOwner | STUB | TRUE without doing anything | yes (1/1) | startup: is it administrator? | x86_shims_win32_ui.cpp:711 | C |

### AVIFIL32.dll (8)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| AVIFileCreateStreamA | STUB | E_FAIL: video recording does not exist | no (0/1) | in-game video capture | x86_shims_win32_ui.cpp:1423 | B |
| AVIFileExit | STUB | S_OK without doing anything | no (0/1) | video capture | x86_shims_win32_ui.cpp:1412 | B |
| AVIFileInit | STUB | S_OK without doing anything | no (0/1) | video capture | x86_shims_win32_ui.cpp:1411 | B |
| AVIFileOpenA | STUB | E_FAIL: the game cannot record; a real AVI (RIFF) writer is missing | no (0/1) | video capture | x86_shims_win32_ui.cpp:1419 | B |
| AVIFileRelease | STUB | Nothing to release | no (0/1) | video capture | x86_shims_win32_ui.cpp:1413 | B |
| AVIStreamRelease | STUB | Nothing to release | no (0/1) | video capture | x86_shims_win32_ui.cpp:1416 | B |
| AVIStreamSetFormat | STUB | Fakes S_OK | no (0/1) | video capture | x86_shims_win32_ui.cpp:1427 | B |
| AVIStreamWrite | STUB | Fakes S_OK and discards the frames | no (0/1) | video capture | x86_shims_win32_ui.cpp:1431 | B |

### d3d9.dll (1)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| Direct3DCreate9 | FAITHFUL | — | yes (1/1) | video (another session) | x86_shims_dx.cpp:1563 | — |

### DSOUND.dll (1)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| DirectSoundCreate | FAITHFUL | See the COM table | yes (1/1) | sound | x86_shims_dx.cpp:1532 | — |

### GDI32.dll (16)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| CreateCompatibleBitmap | STUB | Fixed handle 0x6C60 | no (0/1) | GDI: screenshot (0x6d8a30) | x86_shims_win32_ui.cpp:1841 | B |
| CreateCompatibleDC | STUB | Fixed handle 0x6C30 | no (0/1) | GDI: screenshot | x86_shims_win32_ui.cpp:1625 | B |
| CreateDCA | PARTIAL | Returns the single HDC; enough for GetDeviceCaps | yes (1/1) | desktop query (0x688221) | x86_shims_win32_ui.cpp:1862 | C |
| CreateDIBSection | STUB | Fixed 1 MB without reading BITMAPINFO: with 1552×1008×32 bpp (6 MB) the game writes outside the block | no (0/1) | GDI: screenshot (0x6d8bde) | x86_shims_win32_ui.cpp:1913 | B |
| CreateSolidBrush | STUB | Fixed handle; Direct3D covers the background | yes (1/1) | window background | x86_shims_win32_ui.cpp:1622 | C |
| DeleteDC | STUB | TRUE; there are no real DCs | yes (1/3) | GDI | x86_shims_win32_ui.cpp:1526 | C |
| DeleteObject | FAITHFUL | Only deletes the cursor bitmaps (the only real ones) | yes (2/10) | GDI / cursor | x86_shims_win32_ui.cpp:1537 | — |
| GetClipBox | PARTIAL | Always the whole desktop | no (0/1) | GDI | x86_shims_win32_ui.cpp:1766 | C |
| GetDCOrgEx | STUB | TRUE without writing the POINT; does not run | no (0/1) | GDI | x86_shims_win32_ui.cpp:1631 | C |
| GetDIBits | PARTIAL | Real for cursors; on another bitmap it pretends to have copied the lines and writes nothing | no (0/4) | GDI / cursor / capture | x86_shims_win32_ui.cpp:1932 | B |
| GetDeviceCaps | PARTIAL | Covers HORZRES/VERTRES/BITSPIXEL/PLANES/LOGPIXELS; the other indices give 0 (VREFRESH, SIZEPALETTE... are missing) | yes (1/3) | display detection | x86_shims_win32_ui.cpp:1776 | C |
| GetObjectA | PARTIAL | Real for cursors; for another object it returns all zeros with success | no (0/2) | GDI / cursor | x86_shims_win32_ui.cpp:1818 | B |
| GetStockObject | STUB | Fixed handle | no (0/1) | GDI | x86_shims_win32_ui.cpp:1628 | C |
| SelectObject | STUB | Fixed handle 0x6C50 instead of the previous object; there are no real DCs | no (0/2) | GDI | x86_shims_win32_ui.cpp:1762 | C |
| SetDIBits | STUB | Pretends to have copied the lines | no (0/1) | GDI: screenshot | x86_shims_win32_ui.cpp:1981 | B |
| StretchBlt | STUB | TRUE without copying pixels | no (0/2) | GDI: screenshot | x86_shims_win32_ui.cpp:1990 | B |

### IMM32.dll (8)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| ImmGetCandidateListW | STUB | Always 0: no candidates | no (0/1) | IME (ja/ko/zh) | x86_shims_win32_ui.cpp:1236 | B |
| ImmGetCompositionStringW | STUB | Always 0: no composition | no (0/1) | IME (ja/ko/zh) | x86_shims_win32_ui.cpp:1228 | B |
| ImmGetContext | STUB | Fixed HIMC 0x6A00 even if there is no IME; the honest answer is NULL or a real context | yes (1/1) | IME / text field | x86_shims_win32_ui.cpp:1210 | B |
| ImmGetOpenStatus | FAITHFUL | Fixed FALSE: correct with the IME closed | yes (1/1) | IME / text field | x86_shims_win32_ui.cpp:1217 | — |
| ImmNotifyIME | STUB | TRUE without doing anything | no (0/1) | IME | x86_shims_win32_ui.cpp:1224 | B |
| ImmReleaseContext | FAITHFUL | — | yes (1/1) | IME | x86_shims_win32_ui.cpp:1213 | — |
| ImmSetCompositionStringW | STUB | TRUE without doing anything | no (0/1) | IME | x86_shims_win32_ui.cpp:1232 | B |
| ImmSetOpenStatus | STUB | TRUE without doing anything | no (0/1) | IME | x86_shims_win32_ui.cpp:1220 | B |

### KERNEL32.dll (177)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| CloseHandle | PARTIAL | With events, mutexes and semaphores it returns TRUE without destroying them: leak, a named object keeps "existing" and after 262,144 handles IsSyncHandle stops recognizing them (CloseHandle fails). Threads the same | yes (14/30) | core | x86_shims_kernel.cpp:1380 | B |
| CompareStringA | PARTIAL | Ordinal comparison; only NORM_IGNORECASE and only ASCII. Windows sorts by language (á next to a, ignores hyphens); no cch=0/invalid flags or SetLastError | no (0/2) | text: alphabetical order of lists (0x10c6112, strcoll) | x86_shims_kernel.cpp:2751 | A |
| CompareStringW | PARTIAL | Same as CompareStringA | no (0/2) | text: alphabetical order (CRT strcoll/wcscoll) | x86_shims_kernel.cpp:2757 | A |
| CopyFileA | FAITHFUL | No static reference in the exe (it uses CopyFileW) | no static reference | files | x86_shims_kernel.cpp:1686 | — |
| CreateDirectoryA | FAITHFUL | — | yes (1/1) | files / saving | x86_shims_kernel.cpp:1456 | — |
| CreateEventA | FAITHFUL | — | yes (2/2) | threads | x86_shims_sync.cpp:205 | — |
| CreateFileA | PARTIAL | Ignores share mode (there is never ERROR_SHARING_VIOLATION) and flags (DELETE_ON_CLOSE); opening a folder "works" instead of ERROR_ACCESS_DENIED; creates parent folders that Windows requires to exist; CREATE_ALWAYS does not give ERROR_ALREADY_EXISTS. Lives in win32_vfs.cpp | yes (2/7) | files / saving / streams | x86_shims_kernel.cpp:206 | B |
| CreateFileMappingA | PARTIAL | Real since shims-lote-s2; missing the name (does not share with another process or give ERROR_ALREADY_EXISTS) and OpenFileMapping | yes (1/3) | cRZTimer, STLport streams, D3DX | x86_shims_kernel.cpp:683 | B |
| CreateFileW | PARTIAL | Like CreateFileA | no (0/2) | files (D3DX) | x86_shims_kernel.cpp:220 | B |
| CreateMutexA | FAITHFUL | — | yes (3/4) | threads | x86_shims_sync.cpp:231 | — |
| CreateProcessA | STUB | Fails with ERROR_FILE_NOT_FOUND, honest; there are no child processes in the guest | no (0/1) | CRT _spawn/system (0xe71a79) | x86_shims_kernel.cpp:1878 | C |
| CreateThread | FAITHFUL | — | yes (2/2) | threads | x86_shims_kernel.cpp:1995 | — |
| DeleteCriticalSection | FAITHFUL | — | yes (4/6) | threads | x86_shims_kernel.cpp:881 | — |
| DeleteFileA | FAITHFUL | — | no (0/3) | files | x86_shims_kernel.cpp:1659 | — |
| EnterCriticalSection | FAITHFUL | — | yes (6/10) | threads | x86_shims_kernel.cpp:863 | — |
| EnumResourceNamesA | STUB | FALSE; macOS sets the icon | yes (1/1) | window icon (0x697b9b) | x86_shims_kernel.cpp:2892 | C |
| EnumSystemLocalesA | STUB | TRUE without calling the callback: the CRT does not find the language and setlocale(LC_COLLATE, language) fails. LC_COLLATE, LC_MONETARY, LC_NUMERIC and LC_TIME stay in "C", and it never reaches _setmbcp(-4). Runs on every launch (chain 0x10c61f9 → 0x4108f0 → 0xe5e63e) | yes (1/3) | language: the game's setlocale (0x10c61d4 → CRT 0xe68506) | x86_shims_kernel_misc.cpp:423 | A |
| ExitProcess | PARTIAL | Only ends the calling thread; from a thread that is not the main one the program keeps going. Does not pass the exit code | yes (1/3) | exit | x86_shims_kernel.cpp:383 | B |
| ExitThread | FAITHFUL | — | yes (1/1) | threads | x86_shims_kernel.cpp:2052 | — |
| FileTimeToLocalFileTime | PARTIAL | Copies without applying the time zone | yes (3/6) | file dates: CRT _stat (0x10afe50) → dates of packages, thumbnails, snapshots and Downloads folders | x86_shims_kernel.cpp:2993 | A |
| FileTimeToSystemTime | STUB | Always 2026-01-01 12:00, ignores the input: every .package has the same date and the comparison at 0x73ff80 (saved date vs. package date) never detects a changed file | yes (3/4) | file dates: CRT _stat (0x10afe6c/0x10afef3/0x10aff7c) | x86_shims_kernel.cpp:3013 | A |
| FindClose | FAITHFUL | — | yes (1/2) | files | x86_shims_kernel.cpp:2495 | — |
| FindCloseChangeNotification | FAITHFUL | — | yes (1/1) | folder watcher | x86_shims_kernel.cpp:3402 | — |
| FindFirstChangeNotificationA | PARTIAL | Valid handle that is never signaled: dropping a .package with the game open is not detected. On Mac this is done with FSEvents | yes (1/1) | folder watcher (0x7c0086, Downloads) | x86_shims_kernel.cpp:3369 | B |
| FindFirstFileA | PARTIAL | Empty 8.3 names and the three dates equal (mtime); no read-only or hidden attribute; no dwReserved. Real data and date | yes (1/1) | files | x86_shims_kernel.cpp:2449 | B |
| FindNextChangeNotification | PARTIAL | Like FindFirstChangeNotificationA | yes (1/1) | folder watcher | x86_shims_kernel.cpp:3394 | B |
| FindNextFileA | PARTIAL | Like FindFirstFileA | no (0/1) | files | x86_shims_kernel.cpp:2477 | B |
| FindResourceA | PARTIAL | Only the first language | no (0/1) | exe resources | x86_shims_kernel_misc.cpp:151 | C |
| FlushConsoleInputBuffer | STUB | There is no console | no (0/1) | console | x86_shims_kernel_misc.cpp:299 | C |
| FlushFileBuffers | STUB | TRUE without flushing: the data stays in the VFS stdio buffer. If the game dies before closing, it is lost, and another handle to the same file reads stale data. Missing fflush + fsync (F_FULLFSYNC optional) | yes (1/2) | saving (0x41e6eb) | x86_shims_kernel.cpp:1644 | A |
| FormatMessageA | PARTIAL | Text "Win32 status 0x…" instead of the message; ignores FROM_STRING, arguments and language | no (0/2) | error messages | x86_shims_kernel.cpp:1897 | B |
| FreeEnvironmentStringsA | FAITHFUL | — | no (0/1) | CRT | x86_shims_kernel_misc.cpp:142 | — |
| FreeEnvironmentStringsW | FAITHFUL | — | yes (1/1) | CRT | x86_shims_kernel.cpp:1247 | — |
| FreeLibrary | PARTIAL | Does not unload (on purpose: the pointers handed out stay alive) | yes (5/19) | modules | x86_guest_modules.cpp:706 | C |
| GetACP | STUB | Fixed 1252: Polish, Czech, Hungarian, Russian, Thai, ja, ko and zh come out wrong (open in AGENTS.md "Languages") | yes (2/2) | text / languages | x86_shims_kernel.cpp:957 | B |
| GetCPInfo | PARTIAL | Always MaxCharSize 1: missing LeadByte for 932/936/949/950, DefaultChar and the failure with invalid pages | yes (2/5) | text / CRT mbcs | x86_shims_kernel.cpp:962 | B |
| GetCommandLineA | PARTIAL | Fixed "Sims2EP9.exe", no arguments: game flags cannot be passed; it is not the real guest's | yes (1/1) | startup: arguments | x86_shims_kernel.cpp:917 | B |
| GetCommandLineW | PARTIAL | Same as GetCommandLineA, and without quotes | yes (2/2) | startup: arguments | x86_shims_kernel.cpp:928 | B |
| GetComputerNameA | PARTIAL | Fixed "MACKY-MAC"; no ERROR_BUFFER_OVERFLOW | yes (1/1) | identity | x86_shims_kernel.cpp:3035 | C |
| GetConsoleMode | STUB | FALSE: there is no console | no (0/1) | console | x86_shims_kernel_misc.cpp:269 | C |
| GetCurrentDirectoryA | PARTIAL | Fixed path "C:\Program Files\The Sims 2\EP9\TSBin"; does not follow SetCurrentDirectory | yes (1/3) | files / CRT _getcwd (0xe5f9e8) | x86_shims_kernel.cpp:2501 | B |
| GetCurrentProcess | FAITHFUL | — | yes (4/14) | core | x86_shims_kernel.cpp:1138 | — |
| GetCurrentProcessId | FAITHFUL | — | yes (4/7) | core | x86_shims_kernel.cpp:440 | — |
| GetCurrentThread | FAITHFUL | — | yes (2/9) | threads | x86_shims_kernel.cpp:450 | — |
| GetCurrentThreadId | FAITHFUL | — | yes (6/10) | threads | x86_shims_kernel.cpp:445 | — |
| GetDateFormatA | STUB | Always "2026-11-27". It does not run today because setlocale fails; once EnumSystemLocalesA is fixed it becomes active: they go together | no (0/1) | CRT strftime with the language's LC_TIME (0xe66c09) | x86_shims_kernel.cpp:2783 | A |
| GetDiskFreeSpaceA | STUB | Constant ~60 GB; it should use statvfs | no (0/1) | disk space | x86_shims_kernel_misc.cpp:223 | B |
| GetDiskFreeSpaceExA | STUB | Fixed 50 GB; the 0x40014 full-disk question never shows up. Ignores the path | yes (1/1) | startup: low space (0xee455f) | x86_shims_kernel.cpp:2580 | B |
| GetDriveTypeA | STUB | Always DRIVE_FIXED: an invalid path should give DRIVE_NO_ROOT_DIR | yes (1/4) | CRT _stat/_getdcwd, disc installer | x86_shims_kernel.cpp:2592 | B |
| GetEnvironmentStrings | PARTIAL | Fixed block "PATH=C:\"; does not reflect SetEnvironmentVariable | no (0/1) | CRT | x86_shims_kernel_misc.cpp:133 | C |
| GetEnvironmentStringsW | PARTIAL | Same | yes (1/1) | CRT | x86_shims_kernel.cpp:1236 | C |
| GetEnvironmentVariableA | PARTIAL | Only sees what the guest set: TEMP, USERPROFILE, WINDIR, etc. are missing | no (0/1) | configuration | x86_shims_kernel_misc.cpp:115 | B |
| GetExitCodeProcess | STUB | Fixed STILL_ACTIVE; there are no children | no (0/1) | processes | x86_shims_kernel.cpp:1821 | C |
| GetExitCodeThread | FAITHFUL | — | yes (1/1) | threads | x86_shims_sync.cpp:389 | — |
| GetFileAttributesA | PARTIAL | Only DIRECTORY or NORMAL (the search gives ARCHIVE): does not report read-only or hidden; never ERROR_PATH_NOT_FOUND | no (0/2) | files | x86_shims_kernel.cpp:1589 | B |
| GetFileInformationByHandle | PARTIAL | No dates, volume serial or index; an invalid handle gives TRUE | no (0/1) | CRT _fstat | x86_shims_kernel.cpp:2307 | B |
| GetFileSize | FAITHFUL | — | yes (1/5) | files | x86_shims_kernel.cpp:1539 | — |
| GetFileType | STUB | Always FILE_TYPE_CHAR: STLport treats every file as non-regular, so it does not map, in_avail/size give 0 and the CRT marks FDEV (_isatty true). It should give FILE_TYPE_DISK for files, CHAR for standard handles and UNKNOWN + error if invalid | yes (3/5) | STLport streams (0xe56565 = __is_regular_file) and CRT _open (0xe6ecb9) | x86_shims_kernel.cpp:1058 | A |
| GetFullPathNameA | STUB | Returns the input as is and lpFilePart = NULL: does not resolve relative paths, "..", or "X:." | yes (1/6) | CRT _fullpath/_getdcwd (0xe5f8b4, "X:.") | x86_shims_kernel.cpp:2524 | B |
| GetLastError | FAITHFUL | Stored per guest thread (x86_hybrid.cpp:1971); does not write TEB+0x34 | yes (5/53) | core | x86_shims_kernel.cpp:378 | — |
| GetLocalTime | FAITHFUL | — | no (0/3) | clock | x86_shims_kernel.cpp:601 | — |
| GetLocaleInfoA | PARTIAL | Ignores the LCID: everything en-US, and unmodeled LCTYPEs return "en-US". The CRT needs the language/country name, decimal separator and code page of each LCID | yes (2/8) | language: CRT setlocale and keyboard (0x1004) | x86_shims_kernel.cpp:2687 | A |
| GetLocaleInfoW | PARTIAL | Same as GetLocaleInfoA | no (0/5) | language: CRT localeconv | x86_shims_kernel.cpp:2700 | A |
| GetLogicalDriveStringsA | FAITHFUL | — | no (0/2) | drives | x86_shims_kernel_misc.cpp:214 | — |
| GetModuleFileNameA | FAITHFUL | — | yes (1/5) | modules | x86_guest_modules.cpp:765 | — |
| GetModuleHandleA | FAITHFUL | — | yes (20/25) | modules | x86_guest_modules.cpp:630 | — |
| GetOEMCP | STUB | Fixed 437 | no (0/1) | CRT | x86_shims_kernel.cpp:958 | C |
| GetPriorityClass | STUB | Fixed NORMAL: does not remember SetPriorityClass | yes (1/3) | performance | x86_shims_kernel.cpp:471 | C |
| GetProcAddress | FAITHFUL | — | yes (19/28) | modules | x86_guest_modules.cpp:714 | — |
| GetProcessHeap | FAITHFUL | — | yes (2/7) | memory | x86_shims_kernel.cpp:1333 | — |
| GetProcessTimes | STUB | Zeros: the game's CPU profile stays at 0. Real CPU time is missing | yes (1/1) | CPU meter (0xfd1330) | x86_shims_kernel.cpp:1828 | B |
| GetStartupInfoA | FAITHFUL | — | yes (2/2) | startup | x86_shims_kernel.cpp:939 | — |
| GetStdHandle | PARTIAL | Fake handles 0x10-0x1F; an app without a console gets 0 | yes (1/3) | CRT | x86_shims_kernel.cpp:1055 | C |
| GetStringTypeA | STUB | Everything C1_DEFINED: nothing is a letter, uppercase, space or digit | no (0/2) | CRT ctype/mbctype | x86_shims_kernel_misc.cpp:393 | B |
| GetStringTypeW | STUB | Everything C1_DEFINED (0x100). The _mbctype/_mbcasemap tables stay empty; today nobody reads them except parse_cmdline, but with setlocale(LC_CTYPE) isalpha/toupper would be zero. cch -1 not supported | yes (2/4) | CRT: mbctype tables (0xe68839, on every launch) | x86_shims_kernel.cpp:972 | B |
| GetSystemInfo | PARTIAL | No dwActiveProcessorMask, dwProcessorType or dwAllocationGranularity (0; it should be 65536) | yes (2/6) | CPU, D3DX, meter (2 sites run) | x86_shims_kernel.cpp:832 | B |
| GetSystemTimeAsFileTime | FAITHFUL | — | yes (4/4) | clock | x86_shims_kernel.cpp:577 | — |
| GetTempPathA | PARTIAL | Fixed C:\Temp\; returns 8 even if the buffer is too small (Windows gives the size with NUL) | no (0/1) | temporary files | x86_shims_kernel.cpp:1411 | B |
| GetThreadPriority | STUB | Fixed 0: does not remember SetThreadPriority | yes (1/3) | threads / CPU measurement | x86_shims_kernel.cpp:463 | B |
| GetTickCount | FAITHFUL | — | yes (1/2) | clock | x86_shims_kernel.cpp:532 | — |
| GetTimeFormatA | STUB | Always "13:00:00". Goes with EnumSystemLocalesA | no (0/1) | CRT strftime with the language's LC_TIME | x86_shims_kernel.cpp:2804 | A |
| GetTimeZoneInformation | PARTIAL | Only Bias: no names or daylight saving dates (correct in practice for the current time; wrong for old dates in zones with DST) | yes (1/1) | CRT localtime | x86_shims_kernel.cpp:589 | B |
| GetUserDefaultLCID | FAITHFUL | — | no (0/2) | language | x86_shims_kernel.cpp:2235 | — |
| GetVersion | FAITHFUL | — | yes (5/7) | startup | x86_shims_kernel.cpp:1061 | — |
| GetVersionExA | FAITHFUL | — | yes (5/8) | startup | x86_shims_kernel.cpp:1062 | — |
| GetVolumeInformationA | FAITHFUL | Done in shims-lote-s2 | yes (2/2) | file dates: NTFS? (0x750ba0, 0x7ad2d0) | x86_shims_kernel.cpp:2605 | — |
| GetWindowsDirectoryA | FAITHFUL | — | yes (1/4) | paths | x86_shims_kernel.cpp:2217 | — |
| GlobalAlloc | FAITHFUL | — | no (0/3) | clipboard | x86_shims_kernel.cpp:1953 | — |
| GlobalFree | FAITHFUL | — | no (0/6) | clipboard | x86_shims_kernel.cpp:1965 | — |
| GlobalLock | PARTIAL | Fixed memory: handle = pointer (valid) | no (0/3) | clipboard | x86_shims_kernel.cpp:1970 | C |
| GlobalMemoryStatus | PARTIAL | Fixed dwMemoryLoad 25; AvailPhys and AvailVirtual are constants, they do not measure usage | yes (1/4) | memory tuning (0xeb8825) | x86_shims_kernel.cpp:1401 | B |
| GlobalSize | FAITHFUL | — | no (0/2) | clipboard | x86_shims_kernel.cpp:1976 | — |
| GlobalUnlock | PARTIAL | Fixed TRUE; does not keep a lock count | no (0/6) | clipboard | x86_shims_kernel.cpp:1973 | C |
| HeapAlloc | FAITHFUL | — | yes (3/8) | memory | x86_shims_kernel.cpp:1338 | — |
| HeapCreate | PARTIAL | All heaps are the same one; HeapDestroy does not free | yes (1/1) | memory | x86_shims_kernel.cpp:1098 | C |
| HeapDestroy | STUB | Does not free | no (0/1) | memory | x86_shims_kernel.cpp:1102 | C |
| HeapFree | FAITHFUL | — | yes (2/7) | memory | x86_shims_kernel.cpp:1347 | — |
| HeapReAlloc | FAITHFUL | — | yes (1/3) | memory | x86_shims_kernel.cpp:1036 | — |
| HeapSize | FAITHFUL | — | yes (1/1) | memory | x86_shims_kernel.cpp:1030 | — |
| InitializeCriticalSection | PARTIAL | Does not write the structure or clear the previous state at that address: if the memory is reused without DeleteCriticalSection an old owner remains (a permanent deadlock is possible) | yes (4/5) | threads | x86_shims_kernel.cpp:645 | B |
| InterlockedCompareExchange | FAITHFUL | — | yes (2/2) | threads | x86_shims_kernel.cpp:2969 | — |
| InterlockedDecrement | FAITHFUL | — | yes (13/22) | threads | x86_shims_kernel.cpp:2938 | — |
| InterlockedExchange | FAITHFUL | — | yes (2/5) | threads | x86_shims_kernel.cpp:2949 | — |
| InterlockedIncrement | FAITHFUL | — | yes (10/19) | threads | x86_shims_kernel.cpp:2927 | — |
| IsBadCodePtr | FAITHFUL | — | no (0/1) | diagnostics | x86_shims_kernel_misc.cpp:190 | — |
| IsBadReadPtr | PARTIAL | Only tests the first 64 bytes | no (0/2) | diagnostics | x86_shims_kernel.cpp:388 | B |
| IsBadWritePtr | STUB | Only checks NULL; everything else "is writable" | no (0/1) | diagnostics | x86_shims_kernel.cpp:397 | B |
| IsProcessorFeaturePresent | PARTIAL | Only 6, 10 and 23; missing MMX (3), RDTSC (8) and SSE3 (13). 3DNow! (7) correctly at 0 | yes (1/1) | D3DX: SSE path | x86_shims_kernel.cpp:1109 | C |
| IsValidCodePage | STUB | TRUE for everything | no (0/1) | CRT | x86_shims_kernel.cpp:959 | B |
| IsValidLocale | STUB | TRUE for everything | no (0/1) | CRT setlocale | x86_shims_kernel.cpp:2770 | B |
| LCMapStringA | PARTIAL | Host tolower/toupper in C: ASCII only, no 1252 accents, no LCMAP_SORTKEY | no (0/5) | ANSI CRT | x86_shims_kernel_misc.cpp:405 | B |
| LCMapStringW | STUB | Copies without changing case; ignores the flags, and with cch -1 returns 1. Goes with GetStringTypeW | yes (3/6) | CRT: case tables (0xe6615c, 0xe6620b) | x86_shims_kernel.cpp:983 | B |
| LeaveCriticalSection | FAITHFUL | — | yes (5/8) | threads | x86_shims_kernel.cpp:872 | — |
| LoadLibraryA | FAITHFUL | — | yes (8/23) | modules | x86_guest_modules.cpp:678 | — |
| LoadLibraryW | FAITHFUL | — | no (0/1) | modules | x86_guest_modules.cpp:684 | — |
| LoadResource | FAITHFUL | — | no (0/1) | exe resources | x86_shims_kernel_misc.cpp:166 | — |
| LocalAlloc | FAITHFUL | — | yes (1/1) | memory | x86_shims_win32_ui.cpp:583 | — |
| LocalFileTimeToFileTime | PARTIAL | Copies without a time zone | no (0/2) | CRT _utime (0x10b00da) | x86_shims_kernel.cpp:2993 | B |
| LocalFree | FAITHFUL | — | yes (2/3) | memory | x86_shims_win32_ui.cpp:589 | — |
| LockResource | FAITHFUL | — | no (0/1) | exe resources | x86_shims_kernel_misc.cpp:174 | — |
| MapViewOfFile | FAITHFUL | Done in shims-lote-s2; FILE_MAP_WRITE goes back to the file only on flush or unmap | yes (1/3) | cRZTimer, streams, D3DX | x86_shims_kernel.cpp:685 | — |
| MoveFileA | FAITHFUL | — | no (0/1) | files | x86_shims_kernel.cpp:1670 | — |
| MultiByteToWideChar | PARTIAL | Only 1252/ACP; UTF-8 (65001) and pages 125x/93x/949/950 copy the raw byte; with a short buffer it returns the total instead of 0 + ERROR_INSUFFICIENT_BUFFER; ignores MB_ERR_INVALID_CHARS. The game converts UTF-8 on its own | yes (5/16) | text: the game's converter (0x4120e6) and CRT | x86_shims_kernel.cpp:1280 | B |
| OpenEventA | FAITHFUL | — | no (0/1) | single instance (0xee28a2) | x86_shims_sync.cpp:247 | — |
| OutputDebugStringA | FAITHFUL | — | no (0/7) | diagnostics | x86_shims_kernel.cpp:548 | — |
| PeekNamedPipe | STUB | FALSE without an error | no (0/1) | CRT _fstat | x86_shims_kernel_misc.cpp:312 | C |
| PulseEvent | PARTIAL | Leaves the event signaled until the next wait: spurious wakeup if nobody was waiting, and a manual event stays signaled forever | yes (1/2) | GZ events (0xec74e6: auto-reset Signal; runs) | x86_shims_sync.cpp:278 | B |
| QueryPerformanceCounter | FAITHFUL | — | yes (15/21) | clock | x86_shims_kernel.cpp:626 | — |
| QueryPerformanceFrequency | FAITHFUL | — | yes (3/6) | clock | x86_shims_kernel.cpp:636 | — |
| QueueUserAPC | FAITHFUL | — | yes (1/1) | GZ threads | x86_shims_kernel.cpp:2919 | — |
| RaiseException | FAITHFUL | — | yes (1/3) | C++ exceptions | x86_shims_kernel.cpp:3269 | — |
| ReadConsoleInputA | STUB | There is no console | no (0/1) | console | x86_shims_kernel_misc.cpp:305 | C |
| ReadFile | FAITHFUL | lpOverlapped is ignored (the game does not use it) | yes (3/7) | files / saving | x86_shims_kernel.cpp:1356 | — |
| ReleaseMutex | FAITHFUL | — | yes (3/4) | threads | x86_shims_sync.cpp:306 | — |
| RemoveDirectoryA | FAITHFUL | — | no (0/3) | files | x86_shims_kernel.cpp:3346 | — |
| ResetEvent | PARTIAL | An invalid handle gives TRUE | yes (1/1) | threads | x86_shims_sync.cpp:268 | B |
| ResumeThread | FAITHFUL | — | yes (1/1) | threads | x86_shims_kernel.cpp:2006 | — |
| RtlUnwind | FAITHFUL | — | no (0/1) | C++ exceptions | x86_shims_kernel.cpp:3305 | — |
| SetConsoleCtrlHandler | STUB | There is no console | no (0/1) | console | x86_shims_kernel_misc.cpp:263 | C |
| SetConsoleMode | STUB | There is no console | no (0/1) | console | x86_shims_kernel_misc.cpp:269 | C |
| SetEndOfFile | FAITHFUL | Done in shims-lote-s2 | yes (2/3) | saving | x86_shims_kernel.cpp:1637 | — |
| SetEnvironmentVariableA | PARTIAL | Stores it, but GetEnvironmentStrings does not reflect it | no (0/2) | CRT _putenv | x86_shims_kernel_misc.cpp:125 | C |
| SetEvent | PARTIAL | An invalid handle gives TRUE instead of ERROR_INVALID_HANDLE | yes (2/3) | threads | x86_shims_sync.cpp:259 | B |
| SetFileAttributesA | STUB | TRUE if it exists, but applies nothing (READONLY); no static reference | no static reference | files | x86_shims_kernel.cpp:1628 | B |
| SetFilePointer | FAITHFUL | Done in shims-lote-s2 | yes (4/20) | files / saving | x86_shims_kernel.cpp:1510 | — |
| SetFileTime | STUB | TRUE without changing the date | no (0/1) | CRT _utime (0x10b0162) | x86_shims_kernel_misc.cpp:239 | B |
| SetHandleCount | FAITHFUL | — | yes (1/1) | CRT | x86_shims_kernel.cpp:1052 | — |
| SetLastError | FAITHFUL | — | yes (4/22) | core | x86_shims_kernel.cpp:1045 | — |
| SetPriorityClass | STUB | TRUE with no effect; the host scheduler is in charge | yes (1/5) | performance | x86_shims_kernel.cpp:479 | C |
| SetStdHandle | STUB | TRUE with no effect | no (0/2) | CRT | x86_shims_kernel_misc.cpp:269 | C |
| SetThreadExecutionState | STUB | Does not create a macOS power assertion (SDL already holds off the screen saver); returns a fixed 0x80000000 | yes (1/2) | keep the display from sleeping (0x694853) | x86_shims_kernel.cpp:2902 | B |
| SetThreadPriority | STUB | TRUE with no effect or record | yes (3/6) | threads (audio, loading) | x86_shims_kernel.cpp:455 | B |
| SetUnhandledExceptionFilter | STUB | Returns 0 and does not store the filter; a guest crash ends the run anyway | yes (4/7) | error reporting | x86_shims_kernel.cpp:1105 | C |
| SizeofResource | FAITHFUL | — | no (0/1) | exe resources | x86_shims_kernel_misc.cpp:180 | — |
| Sleep | FAITHFUL | — | yes (4/12) | clock / threads | x86_shims_kernel.cpp:537 | — |
| SleepEx | FAITHFUL | — | yes (2/3) | GZ threads | x86_shims_sync.cpp:326 | — |
| SuspendThread | FAITHFUL | — | yes (1/2) | threads | x86_shims_kernel.cpp:2010 | — |
| SystemTimeToFileTime | STUB | Constant; ignores the input. Fix together with FileTimeToSystemTime | no (0/1) | CRT _utime (0x10b00b6) | x86_shims_kernel.cpp:3024 | B |
| TerminateProcess | PARTIAL | Like ExitProcess; ignores the handle | no (0/4) | exit | x86_shims_kernel.cpp:1048 | C |
| TlsAlloc | PARTIAL | 64 indices without reuse | no (0/1) | CRT (only without Fls) | x86_shims_kernel.cpp:888 | C |
| TlsFree | STUB | Does not free the index | no (0/1) | CRT | x86_shims_kernel.cpp:892 | C |
| TlsGetValue | FAITHFUL | — | no (0/1) | CRT | x86_shims_kernel.cpp:896 | — |
| TlsSetValue | FAITHFUL | — | no (0/1) | CRT | x86_shims_kernel.cpp:904 | — |
| UnhandledExceptionFilter | PARTIAL | Does not call the registered filter; logs and asks to terminate | no (0/2) | error reporting | x86_shims_kernel.cpp:2128 | C |
| UnmapViewOfFile | FAITHFUL | Done in shims-lote-s2 | yes (1/8) | mappings | x86_shims_kernel.cpp:737 | — |
| VirtualAlloc | FAITHFUL | Ignores protections | yes (4/12) | memory | x86_shims_kernel.cpp:328 | — |
| VirtualFree | FAITHFUL | — | yes (3/10) | memory | x86_shims_kernel.cpp:405 | — |
| VirtualProtect | STUB | TRUE without changing anything; the previous protection is always PAGE_EXECUTE_READ | no (0/3) | code patches (0x6cce32), CRT stack | x86_shims_kernel.cpp:319 | B |
| VirtualQuery | PARTIAL | One page per answer; AllocationBase = the page. The CRT uses AllocationBase for the stack (0xe667f6) | no (0/4) | CRT stack/SEH, pointer validation | x86_shims_kernel_misc.cpp:198 | B |
| WaitForMultipleObjects | PARTIAL | No WAIT_ABANDONED; an unknown handle counts as signaled | yes (2/2) | threads | x86_shims_sync.cpp:353 | B |
| WaitForSingleObject | PARTIAL | No WAIT_ABANDONED (a thread that dies holding a mutex leaves it taken forever); unknown handle = signaled | yes (5/8) | threads | x86_shims_sync.cpp:341 | B |
| WideCharToMultiByte | PARTIAL | Only 1252/ACP; other pages truncate to the low byte; with a short buffer it returns the total instead of 0 + ERROR_INSUFFICIENT_BUFFER; no WC_NO_BEST_FIT_CHARS | yes (4/17) | text: the game's converter (0x412111) and CRT | x86_shims_kernel.cpp:1251 | B |
| WriteFile | FAITHFUL | lpOverlapped is ignored | yes (3/8) | files / saving | x86_shims_kernel.cpp:1566 | — |
| lstrcmpiA | PARTIAL | Only folds ASCII (Windows uses the language) | yes (1/2) | text | x86_shims_kernel.cpp:1183 | B |
| lstrcpyA | FAITHFUL | — | no (0/1) | text | x86_shims_kernel.cpp:1203 | — |
| lstrcpynA | FAITHFUL | — | no (0/1) | text | x86_shims_kernel.cpp:1224 | — |
| lstrlenA | FAITHFUL | — | no (0/1) | text | x86_shims_kernel.cpp:1195 | — |

### MSVFW32.dll (8)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| ICClose | STUB | Nothing to close | no (0/1) | video capture | x86_shims_win32_ui.cpp:1439 | B |
| ICCompressorFree | STUB | Nothing to free | no (0/1) | video capture | x86_shims_win32_ui.cpp:1461 | B |
| ICGetInfo | STUB | 0 | no (0/1) | video capture | x86_shims_win32_ui.cpp:1446 | B |
| ICOpen | STUB | 0 = no codec | no (0/1) | video capture | x86_shims_win32_ui.cpp:1435 | B |
| ICSendMessage | STUB | 0 | no (0/1) | video capture | x86_shims_win32_ui.cpp:1442 | B |
| ICSeqCompressFrame | STUB | NULL | no (0/1) | video capture | x86_shims_win32_ui.cpp:1457 | B |
| ICSeqCompressFrameEnd | STUB | Nothing | no (0/1) | video capture | x86_shims_win32_ui.cpp:1454 | B |
| ICSeqCompressFrameStart | STUB | FALSE | no (0/1) | video capture | x86_shims_win32_ui.cpp:1450 | B |

### ole32.dll (7)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| CoCreateGuid | FAITHFUL | — | no (0/1) | COM | x86_shims_win32_ui.cpp:1379 | — |
| CoCreateInstance | PARTIAL | Only DxDiag; the rest gives E_NOINTERFACE (Windows gives REGDB_E_CLASSNOTREG 0x80040154) | yes (1/4) | COM: real DxDiag; DirectShow (0x10b5470, 0x10b62e8, 0x10b688c) and .lnk shortcut (0x41fc13) | x86_shims_dxdiag.cpp:224 | B |
| CoInitialize | PARTIAL | Always S_OK; the second time it should give S_FALSE | yes (1/2) | COM | x86_shims_win32_ui.cpp:500 | C |
| CoTaskMemFree | STUB | Does not free (small leak; does not run) | no (0/3) | COM | x86_shims_win32_ui.cpp:531 | C |
| CoUninitialize | FAITHFUL | — | yes (1/1) | COM | x86_shims_win32_ui.cpp:522 | — |
| IIDFromString | STUB | Writes an all-zero GUID and S_OK. The real one has to be returned together with DxDiag and GetAdapterIdentifier | yes (1/1) | COM: GPU identifier (0x6b2251, runs) | x86_shims_win32_ui.cpp:1390 | B |
| StringFromGUID2 | STUB | Always "{00000000-…}": matches IIDFromString only because both are zeros | yes (1/1) | COM: GPU identifier (0x6afb57, runs) | x86_shims_win32_ui.cpp:1396 | B |

### OLEAUT32.dll (4)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| SysReAllocString | PARTIAL | Does not free the previous BSTR | no (0/1) | COM (DxDiag/DirectShow) | x86_shims_kernel_misc.cpp:450 | B |
| SysStringLen | FAITHFUL | — | no (0/2) | COM | x86_shims_win32_ui.cpp:1184 | — |
| VariantClear | PARTIAL | Does not free the BSTR | yes (1/1) | COM (DxDiag) | x86_shims_win32_ui.cpp:1195 | B |
| VariantCopy | PARTIAL | Copies the BSTR pointer instead of duplicating it; fix it together with VariantClear or there would be a double free | yes (2/2) | COM (DxDiag) | x86_shims_win32_ui.cpp:1200 | B |

### SHELL32.dll (4)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| SHGetMalloc | STUB | Fake IMalloc: Alloc and Realloc return NULL | no (0/1) | special folders (Win9x) | x86_shims_win32_ui.cpp:1343 | B |
| SHGetPathFromIDListA | PARTIAL | Only Documents and AppData\Local: desktop, fonts, temp, etc. fall into Documents | no (0/1) | special folders | x86_shims_win32_ui.cpp:1251 | B |
| SHGetSpecialFolderLocation | PARTIAL | Own PIDL with the CSIDL; an invalid CSIDL does not fail | no (0/1) | special folders | x86_shims_win32_ui.cpp:1242 | B |
| ShellExecuteA | STUB | 33 = success without opening anything; it should open http(s) in the Mac's browser or return SE_ERR_NOASSOC | no (0/4) | opening web links (4 sites: 0x5e83c6, 0x86ea01, 0x86f2c8, 0x8eeb88) | x86_shims_win32_ui.cpp:1373 | B |

### USER32.dll (84)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| AdjustWindowRectEx | STUB | TRUE without changing the rect; consistent with a borderless window (client = window) | yes (1/2) | window | x86_shims_win32_ui.cpp:1845 | C |
| BeginPaint | FAITHFUL | — | yes (1/1) | window | x86_shims_win32_wnd.cpp:529 | — |
| ChangeClipboardChain | STUB | TRUE without a chain | yes (1/1) | clipboard | x86_shims_win32_ui.cpp:1631 | B |
| CharLowerBuffA | FAITHFUL | — | no (0/1) | text | x86_shims_win32_ui.cpp:1749 | — |
| CharUpperBuffA | FAITHFUL | — | no (0/1) | text | x86_shims_win32_ui.cpp:1736 | — |
| ClientToScreen | FAITHFUL | Done in shims-lote-s2 | yes (1/3) | mouse | x86_shims_win32_wnd.cpp:481 | — |
| CloseClipboard | STUB | TRUE without a clipboard | no (0/2) | clipboard: copy and paste text (0x10bf2c6, 0x10bf5d8) | x86_shims_win32_ui.cpp:1468 | B |
| CreateCursor | STUB | Fixed handle 0x6B02; does not run (excluded: cursor branch) | no (0/1) | cursor | x86_shims_win32_ui.cpp:1926 | C |
| CreateIconIndirect | PARTIAL | No image if the bitmaps do not come from GetIconInfo (excluded: cursor branch) | no (0/1) | cursor / icon | x86_shims_win32_ui.cpp:1575 | C |
| CreateWindowExA | PARTIAL | Does not send WM_NCCREATE/WM_CREATE (on purpose); a nonexistent class does not fail | yes (2/3) | window | x86_shims_win32_wnd.cpp:289 | B |
| DefWindowProcA | PARTIAL | WM_CLOSE marks it destroyed without WM_DESTROY; missing WM_SETTEXT/GETTEXT, WM_SYSCOMMAND, WM_SETCURSOR, WM_WINDOWPOSCHANGED → WM_SIZE/WM_MOVE | yes (1/6) | window | x86_shims_win32_wnd.cpp:566 | B |
| DestroyCursor | FAITHFUL | — | yes (1/4) | cursor | x86_shims_win32_ui.cpp:1531 | — |
| DestroyWindow | PARTIAL | No WM_DESTROY/WM_NCDESTROY, does not destroy children or their timers | yes (2/3) | window (runs on exit) | x86_shims_win32_wnd.cpp:317 | B |
| DispatchMessageA | FAITHFUL | — | yes (2/3) | window | x86_shims_win32_wnd.cpp:644 | — |
| EmptyClipboard | STUB | TRUE without emptying anything | no (0/1) | clipboard | x86_shims_win32_ui.cpp:1468 | B |
| EndPaint | FAITHFUL | — | yes (1/1) | window | x86_shims_win32_wnd.cpp:544 | — |
| EqualRect | FAITHFUL | — | no (0/1) | UI | x86_shims_win32_ui.cpp:1639 | — |
| FillRect | STUB | TRUE without painting; Direct3D covers it | yes (1/4) | GDI background (0x694959) | x86_shims_win32_ui.cpp:1812 | C |
| GetActiveWindow | FAITHFUL | — | yes (1/1) | window (keyboard branch) | x86_shims_win32_wnd.cpp:698 | — |
| GetAncestor | PARTIAL | Always the main window, even if the hwnd is another one or invalid | yes (2/2) | window | x86_shims_win32_ui.cpp:1700 | C |
| GetAsyncKeyState | FAITHFUL | — | yes (1/1) | keyboard (excluded) | x86_shims_win32_wnd.cpp:682 | — |
| GetClassInfoA | STUB | TRUE without filling: the caller thinks the class already exists and does not register it | no (0/1) | secondary windows | x86_shims_win32_ui.cpp:1812 | B |
| GetClientRect | FAITHFUL | — | yes (2/6) | window | x86_shims_win32_wnd.cpp:439 | — |
| GetClipboardData | STUB | NULL: pasting text into a name or biography does nothing | no (0/2) | clipboard: paste | x86_shims_win32_ui.cpp:1519 | B |
| GetCursorInfo | PARTIAL | Fixed position (512,384) | yes (1/1) | entropy (excluded: cursor) | x86_shims_win32_ui.cpp:1551 | C |
| GetCursorPos | FAITHFUL | Done in shims-lote-s2 | no (0/1) | mouse | x86_shims_win32_wnd.cpp:467 | — |
| GetDC | STUB | Single HDC without a reference count; enough without real GDI | yes (1/6) | GDI | x86_shims_win32_ui.cpp:1608 | C |
| GetDesktopWindow | STUB | Returns the game window, not the desktop | no (0/1) | GDI / capture | x86_shims_win32_ui.cpp:1473 | B |
| GetForegroundWindow | FAITHFUL | — | yes (1/1) | window | x86_shims_win32_wnd.cpp:698 | — |
| GetIconInfo | PARTIAL | For an unknown icon it succeeds with zeros (excluded: cursor) | no (0/1) | cursor | x86_shims_win32_ui.cpp:1707 | C |
| GetKeyState | FAITHFUL | — | yes (2/3) | keyboard (excluded) | x86_shims_win32_wnd.cpp:676 | — |
| GetKeyboardLayout | PARTIAL | Fixed 0x04090409 | yes (1/1) | keyboard (excluded) | x86_shims_win32_ui.cpp:1516 | C |
| GetSysColor | STUB | A single color; not visible | yes (1/1) | GDI | x86_shims_win32_ui.cpp:1611 | C |
| GetSysColorBrush | STUB | Fixed handle | yes (1/1) | GDI | x86_shims_win32_ui.cpp:1615 | C |
| GetSystemMetrics | PARTIAL | Missing SM_CXVIRTUALSCREEN/SM_CYVIRTUALSCREEN (78/79), a real SM_SWAPBUTTON, SM_CXDOUBLECLK, SM_MOUSEWHEELPRESENT: they give 0 | no (0/6) | display detection, mouse buttons (SM_SWAPBUTTON) | x86_shims_win32_ui.cpp:1481 | B |
| GetWindowLongA | FAITHFUL | — | yes (3/5) | window | x86_shims_win32_wnd.cpp:351 | — |
| GetWindowPlacement | STUB | Fixed 1024×768 at (0,0), normal showCmd | no (0/1) | window (multi-monitor) | x86_shims_win32_ui.cpp:1657 | B |
| GetWindowRect | FAITHFUL | — | no (0/2) | window | x86_shims_win32_wnd.cpp:439 | — |
| GetWindowThreadProcessId | STUB | Fixed pid 1000 / tid 1001 (correct for the main window) | no (0/1) | window | x86_shims_win32_ui.cpp:1731 | C |
| IntersectRect | FAITHFUL | — | no (0/2) | UI | x86_shims_win32_ui.cpp:1801 | — |
| InvalidateRect | PARTIAL | All or nothing (no partial region); consistent with a game that redraws everything | yes (2/3) | window | x86_shims_win32_wnd.cpp:497 | C |
| IsClipboardFormatAvailable | STUB | Always FALSE | no (0/1) | clipboard | x86_shims_win32_ui.cpp:1519 | B |
| IsIconic | STUB | Fixed FALSE: the game never knows it is minimized and keeps simulating and drawing | yes (1/3) | minimized window (0x6949b0) | x86_shims_win32_ui.cpp:1519 | B |
| IsWindow | FAITHFUL | — | no (0/2) | window | x86_shims_win32_wnd.cpp:325 | — |
| IsZoomed | STUB | Fixed FALSE | yes (1/1) | maximized window (0x6949d0) | x86_shims_win32_ui.cpp:1519 | B |
| KillTimer | FAITHFUL | — | yes (1/1) | window | x86_shims_win32_wnd.cpp:796 | — |
| LoadCursorA | FAITHFUL | — | yes (1/2) | cursor (excluded) | x86_shims_win32_ui.cpp:1692 | — |
| LoadCursorFromFileA | FAITHFUL | — | yes (1/1) | cursor (excluded) | x86_shims_win32_ui.cpp:1598 | — |
| LoadIconA | STUB | Fixed handle; macOS sets the icon | no (0/2) | window icon | x86_shims_win32_ui.cpp:1688 | C |
| LoadImageA | PARTIAL | Real files; resources and bitmaps give a fake handle | no (0/2) | cursor / icon (excluded) | x86_shims_win32_ui.cpp:1903 | C |
| MessageBoxA | FAITHFUL | Native dialog | no (0/6) | dialogs | x86_shims_kernel.cpp:753 | — |
| MoveWindow | PARTIAL | Does not send WM_SIZE or WM_MOVE: after changing the resolution the game does not receive the new size by message | yes (1/1) | window: resize (0x695391, resolution options) | x86_shims_win32_wnd.cpp:426 | A |
| OffsetRect | FAITHFUL | — | no (0/1) | UI | x86_shims_win32_ui.cpp:1790 | — |
| OpenClipboard | STUB | TRUE without opening anything | no (0/2) | clipboard | x86_shims_win32_ui.cpp:1526 | B |
| PeekMessageA | PARTIAL | MSG.pt at (0,0) and MSG.time without GetTickCount's 10,000 ms base (10 s difference) | yes (2/3) | message loop | x86_shims_win32_wnd.cpp:606 | B |
| PostMessageA | FAITHFUL | — | yes (1/2) | window | x86_shims_win32_wnd.cpp:588 | — |
| PostQuitMessage | FAITHFUL | — | yes (1/1) | exit | x86_shims_win32_wnd.cpp:598 | — |
| RegisterClassA | PARTIAL | Registering the same class twice does not give ERROR_CLASS_ALREADY_EXISTS; fixed atom by order | yes (1/2) | window | x86_shims_win32_wnd.cpp:258 | C |
| RegisterClassExA | PARTIAL | Same | yes (1/1) | window | x86_shims_win32_wnd.cpp:258 | C |
| RegisterWindowMessageA | PARTIAL | A new id per call, even if the name repeats | yes (1/1) | single instance (0xee2e98) | x86_shims_win32_ui.cpp:1492 | B |
| ReleaseCapture | STUB | TRUE without state or WM_CAPTURECHANGED | yes (1/3) | mouse: dragging (3 sites) | x86_shims_win32_ui.cpp:1468 | B |
| ReleaseDC | STUB | TRUE | yes (1/6) | GDI | x86_shims_win32_ui.cpp:1631 | C |
| ScreenToClient | FAITHFUL | Done in shims-lote-s2 | yes (1/2) | mouse | x86_shims_win32_wnd.cpp:481 | — |
| SendMessageA | FAITHFUL | — | no (0/2) | window | x86_shims_win32_wnd.cpp:552 | — |
| SetActiveWindow | PARTIAL | No WM_ACTIVATE or WM_SETFOCUS | yes (1/1) | window | x86_shims_win32_wnd.cpp:710 | B |
| SetCapture | STUB | Returns the main window instead of the previous capture and does not capture: releasing outside the window can lose the button-up (depends on SDL capturing) | yes (1/3) | mouse: dragging (0x69566f, runs) | x86_shims_win32_ui.cpp:1619 | B |
| SetClipboardData | STUB | Returns the handle as success and copies nothing | no (0/4) | clipboard: copy (CF_TEXT and CF_UNICODETEXT) | x86_shims_win32_ui.cpp:1670 | B |
| SetClipboardViewer | STUB | 0 without registering; WM_DRAWCLIPBOARD never arrives, so the game does not know whether there is something to paste | yes (1/1) | clipboard (0x10bfb2f, runs) | x86_shims_win32_ui.cpp:1519 | B |
| SetCursor | FAITHFUL | — | yes (1/2) | cursor (excluded) | x86_shims_win32_ui.cpp:1565 | — |
| SetCursorPos | STUB | TRUE without moving the pointer | no (0/1) | mouse: repositioning (0x72e7e4) | x86_shims_win32_ui.cpp:1631 | B |
| SetRect | FAITHFUL | — | no (0/3) | UI | x86_shims_win32_ui.cpp:1866 | — |
| SetTimer | FAITHFUL | — | yes (1/1) | window | x86_shims_win32_wnd.cpp:777 | — |
| SetWindowLongA | FAITHFUL | — | yes (4/5) | window | x86_shims_win32_wnd.cpp:359 | — |
| SetWindowPos | PARTIAL | No WM_WINDOWPOSCHANGED/WM_MOVE; there is no Z order | yes (2/3) | window | x86_shims_win32_wnd.cpp:399 | B |
| SetWindowTextA | STUB | TRUE without changing anything; the app sets the title | yes (1/2) | window title | x86_shims_win32_ui.cpp:1631 | C |
| ShowCursor | FAITHFUL | — | yes (2/4) | cursor (excluded) | x86_shims_win32_ui.cpp:1509 | — |
| ShowWindow | PARTIAL | SW_MINIMIZE/SW_MAXIMIZE/SW_RESTORE only change visibility, with no minimized state and nothing reaching the host | yes (3/4) | window | x86_shims_win32_wnd.cpp:374 | B |
| SystemParametersInfoA | STUB | Only fills SPI_GETWORKAREA; the rest gives TRUE without writing. The wheel stays at 1 line per step (the game's initial value) instead of 3 (Windows default) | yes (5/11) | mouse wheel (0x695597, SPI_GETWHEELSCROLLLINES), special keys | x86_shims_win32_ui.cpp:1883 | A |
| TranslateMessage | FAITHFUL | — | yes (2/3) | keyboard (excluded) | x86_shims_win32_wnd.cpp:667 | — |
| UnregisterClassA | PARTIAL | Does not delete the "#atom" entry | yes (1/1) | window | x86_shims_win32_wnd.cpp:278 | C |
| UpdateWindow | FAITHFUL | — | yes (2/2) | window | x86_shims_win32_wnd.cpp:515 | — |
| ValidateRect | FAITHFUL | — | no (0/1) | window | x86_shims_win32_wnd.cpp:508 | — |
| WaitMessage | FAITHFUL | — | no (0/2) | message loop | x86_shims_win32_wnd.cpp:633 | — |
| wsprintfA | PARTIAL | No '-', '#', precision, %I64, %S/%C or %ls; %c with 0; no 1024 limit | yes (1/4) | text | x86_shims_kernel.cpp:783 | B |

### VERSION.dll (3)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| GetFileVersionInfoA | STUB | FALSE without reading VS_VERSIONINFO or SetLastError | no (0/1) | version of a file (0xeb88bb) | x86_shims_kernel.cpp:266 | B |
| GetFileVersionInfoSizeA | STUB | Always 0: the game does not see the version of any exe or DLL | yes (1/1) | version of a file (0xeb88f0, runs) | x86_shims_kernel.cpp:250 | B |
| VerQueryValueA | STUB | FALSE | no (0/1) | version of a file | x86_shims_kernel.cpp:280 | B |

### WINMM.dll (12)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| mmioAdvance | PARTIAL | Does not run (the game uses its own reader) | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:230 | C |
| mmioAscend | FAITHFUL | — | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:205 | — |
| mmioClose | FAITHFUL | — | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:125 | — |
| mmioDescend | FAITHFUL | — | no (0/2) | RIFF audio | x86_shims_winmm_mmio.cpp:165 | — |
| mmioGetInfo | FAITHFUL | — | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:218 | — |
| mmioOpenA | PARTIAL | Read-only | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:101 | C |
| mmioRead | FAITHFUL | — | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:137 | — |
| mmioSeek | FAITHFUL | — | no (0/2) | RIFF audio | x86_shims_winmm_mmio.cpp:150 | — |
| mmioSetInfo | FAITHFUL | — | no (0/1) | RIFF audio | x86_shims_winmm_mmio.cpp:241 | — |
| timeBeginPeriod | FAITHFUL | 1 ms resolution already guaranteed | yes (1/1) | clock | x86_shims_win32_ui.cpp:873 | — |
| timeEndPeriod | FAITHFUL | — | yes (1/1) | clock | x86_shims_win32_ui.cpp:876 | — |
| timeGetTime | FAITHFUL | — | yes (2/2) | clock | x86_shims_win32_ui.cpp:869 | — |

### WS2_32.dll (27)

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| WSAAsyncSelect | STUB | 0 without events; EA's servers no longer exist | no (0/1) | network | x86_shims_win32_ui.cpp:1134 | C |
| WSACleanup | FAITHFUL | — | yes (1/1) | network | x86_shims_win32_ui.cpp:759 | — |
| WSAGetLastError | FAITHFUL | — | no (0/1) | network | x86_shims_win32_ui.cpp:762 | — |
| WSASetLastError | FAITHFUL | — | no (0/1) | network | x86_shims_win32_ui.cpp:765 | — |
| WSAStartup | FAITHFUL | — | yes (1/1) | network | x86_shims_win32_ui.cpp:744 | — |
| __WSAFDIsSet | STUB | 0 | no (0/1) | network | x86_shims_win32_ui.cpp:782 | C |
| accept | STUB | WSAEWOULDBLOCK | no (0/1) | network | x86_shims_win32_ui.cpp:813 | C |
| bind | STUB | 0 = faked success | no (0/1) | network | x86_shims_win32_ui.cpp:776 | C |
| closesocket | STUB | 0 | no (0/1) | network | x86_shims_win32_ui.cpp:773 | C |
| connect | STUB | 0 = faked connection; the honest answer is WSAENETUNREACH. Never reached because gethostbyname fails | no (0/1) | network | x86_shims_win32_ui.cpp:776 | C |
| gethostbyname | STUB | WSAHOST_NOT_FOUND: honest, cuts the path | no (0/1) | network | x86_shims_win32_ui.cpp:863 | C |
| gethostname | PARTIAL | Fixed "sims2-mac" | no (0/1) | network | x86_shims_win32_ui.cpp:854 | C |
| getpeername | STUB | 0 without filling | no (0/1) | network | x86_shims_win32_ui.cpp:776 | C |
| getsockname | STUB | 0 without filling | no (0/1) | network | x86_shims_win32_ui.cpp:776 | C |
| getsockopt | STUB | 0 without filling | no (0/1) | network | x86_shims_win32_ui.cpp:788 | C |
| inet_addr | PARTIAL | Only a.b.c.d | no (0/1) | network | x86_shims_win32_ui.cpp:829 | C |
| inet_ntoa | FAITHFUL | — | no (0/1) | network | x86_shims_win32_ui.cpp:843 | — |
| ioctlsocket | STUB | 0 without filling | no (0/1) | network | x86_shims_win32_ui.cpp:776 | C |
| listen | STUB | 0 | no (0/1) | network | x86_shims_win32_ui.cpp:782 | C |
| recv | STUB | WSAEWOULDBLOCK | no (0/1) | network | x86_shims_win32_ui.cpp:805 | C |
| recvfrom | STUB | WSAEWOULDBLOCK | no (0/1) | network | x86_shims_win32_ui.cpp:809 | C |
| select | STUB | 0 = nothing ready | no (0/1) | network | x86_shims_win32_ui.cpp:788 | C |
| send | STUB | Pretends to have sent everything | no (0/1) | network | x86_shims_win32_ui.cpp:794 | C |
| sendto | STUB | Pretends to have sent everything | no (0/1) | network | x86_shims_win32_ui.cpp:799 | C |
| setsockopt | STUB | 0 | no (0/1) | network | x86_shims_win32_ui.cpp:788 | C |
| shutdown | STUB | 0 | no (0/1) | network | x86_shims_win32_ui.cpp:782 | C |
| socket | STUB | Fake handle | no (0/1) | network | x86_shims_win32_ui.cpp:769 | C |

## 2. Functions resolved with GetProcAddress

Two engine objects hold the file system's W pointers: `0x1478d80` (constructor `0x41dd48`) and `0x1478db4` (constructor `0x420f0e`); almost all real file operations go through them, not through the A imports. The names in the `.securom`/`Sitext` package (named pipes, `GetAdaptersInfo`, `OpenProcess`, A `Reg*`, `SHGetFolderPathA`, `SetCurrentDirectoryA`...) belong to the embedded protection DLLs (paul.dll, drm_dyndata, CmdLineExt): they are listed as C and are not touched, per project rule.

| Function | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| FlsAlloc | PARTIAL | Global index; stores the callback without using it (_freefls never runs when a thread dies) | yes | CRT: per-thread data (_getptd) | x86_shims_kernel.cpp:1119 | A |
| FlsFree | STUB | TRUE: does not free the index or call the callback | not seen | CRT: per-thread data | x86_shims_kernel.cpp:1124 | A |
| FlsGetValue | PARTIAL | The values are GLOBAL, not per thread: all the game's threads share the CRT's _tiddata (errno, _curexception, strtok, locale). 70 M calls per session | yes | CRT: per-thread data | x86_shims_kernel.cpp:1127 | A |
| FlsSetValue | PARTIAL | Same: the last thread created overwrites the others' pointer and frees it when it ends | yes | CRT: per-thread data | x86_shims_kernel.cpp:1132 | A |
| InitializeCriticalSectionAndSpinCount | PARTIAL | Like InitializeCriticalSection | yes | CRT / threads | x86_shims_kernel.cpp:648 | B |
| IsDebuggerPresent | FAITHFUL | — | yes | diagnostics | x86_shims_kernel.cpp:435 | — |
| CreateFileW | PARTIAL | Like CreateFileA; accepts >4096 without an error | yes | files (it is the game's normal path, 0x41fe5d) | x86_shims_kernel.cpp:220 | B |
| CopyFileW | FAITHFUL | — | yes (log) | saving | x86_shims_kernel.cpp:1686 | — |
| MoveFileExW | FAITHFUL | — | yes (log) | saving: package replacement | x86_shims_kernel.cpp:1670 | — |
| FindFirstFileW | PARTIAL | Like FindFirstFileA | yes | files | x86_shims_kernel.cpp:2449 | B |
| FindNextFileW | PARTIAL | Like FindFirstFileA | yes (0x421470) | files | x86_shims_kernel.cpp:2477 | B |
| DeleteFileW | FAITHFUL | — | yes (0x420605) | saving | x86_shims_kernel.cpp:1659 | — |
| GetFileAttributesW | PARTIAL | Like GetFileAttributesA | yes (0x4202f5) | files | x86_shims_kernel.cpp:1597 | B |
| SetFileAttributesW | STUB | Only checks that it exists; it also truncates the path to 1 byte per character (not UTF-8): fails with non-ASCII names | not seen | files | x86_shims_kernel.cpp:1631 | B |
| GetLongPathNameA | PARTIAL | Returns the input: does not check that it exists or fix case | no | files | x86_shims_kernel.cpp:2551 | B |
| GetLongPathNameW | PARTIAL | Same | no | files | x86_shims_kernel.cpp:2561 | B |
| GetTempPathW | PARTIAL | Fixed C:\Temp\ | no | temporary files | x86_shims_kernel.cpp:1422 | B |
| GetDiskFreeSpaceExW | STUB | Fixed 50 GB | yes (0x420ca5) | saving: disk space | x86_shims_kernel.cpp:2580 | B |
| CreateDirectoryW | FAITHFUL | — | yes (0x421d67) | saving | x86_shims_kernel.cpp:1465 | — |
| RemoveDirectoryW | FAITHFUL | — | no | files | x86_shims_kernel.cpp:3346 | — |
| GetWindowsDirectoryW | FAITHFUL | — | no | paths | x86_shims_kernel.cpp:2224 | — |
| SHGetFolderPathW | PARTIAL | APPDATA (0x1A) and LOCAL_APPDATA (0x1C) give Local; everything else (desktop, fonts, Windows, Program Files) falls into Documents; no E_INVALIDARG or folder creation | the address is checked, the call is not | special folders | x86_shims_win32_ui.cpp:1272 | B |
| GetModuleFileNameW | FAITHFUL | — | yes | modules | x86_guest_modules.cpp:776 | — |
| GetProcessTimes | STUB | See the static table | yes | CPU meter | x86_shims_kernel.cpp:1828 | B |
| GetProcessMemoryInfo | STUB | Fixed 64 MB; the rest zero | no | memory diagnostics | x86_shims_kernel.cpp:2979 | B |
| EnumDisplayMonitors | FAITHFUL | — | resolved; the game does not call it | multimon.h | x86_shims_win32_ui.cpp:2264 | — |
| MonitorFromPoint | PARTIAL | Always monitor 1 (ignores MONITOR_DEFAULTTONULL) | resolved | multimon.h | x86_shims_win32_ui.cpp:2298 | C |
| MonitorFromRect | PARTIAL | Same | resolved | multimon.h | x86_shims_win32_ui.cpp:2251 | C |
| MonitorFromWindow | PARTIAL | Same | resolved | multimon.h | x86_shims_win32_ui.cpp:2251 | C |
| GetMonitorInfoA | PARTIAL | rcWork = rcMonitor (ignores the Dock and the menu bar) | resolved and used at 0x687e80 | window size | x86_shims_win32_ui.cpp:2221 | B |
| EnumDisplayDevicesA | PARTIAL | A single adapter; empty DeviceID and DeviceKey | resolved | multimon.h | x86_shims_win32_ui.cpp:2279 | C |
| DirectDrawCreate | FAITHFUL | Own DirectDraw bridge (x86_ddraw.cpp) | no (0x6d86ae) | display detection, measurement | — | — |
| ImmDisableTextFrameService | FAITHFUL | — | yes | IME | x86_shims_win32_ui.cpp:1207 | — |
| NvCplGetDataInt | FAITHFUL | FALSE on purpose | yes | GPU detection | x86_shims_kernel.cpp:2912 | — |
| NvCplSetDataInt | FAITHFUL | FALSE on purpose | yes | GPU detection | x86_shims_kernel.cpp:2912 | — |
| Direct3DShaderValidatorCreate9 | FAITHFUL | another session | yes | D3DX | x86_shims_dx.cpp:1503 | — |
| CryptAcquireContextA | PARTIAL | Success with a fixed handle; provider, container and flags ignored | no | OpenSSL entropy (0x1111db0) | x86_shims_win32_ui.cpp:974 | C |
| CryptGenRandom | FAITHFUL | — | no | OpenSSL entropy | x86_shims_win32_ui.cpp:986 | — |
| CryptReleaseContext | FAITHFUL | — | no | OpenSSL entropy | x86_shims_win32_ui.cpp:982 | — |
| GetCursorInfo | PARTIAL | Fixed position (excluded: cursor) | no | OpenSSL entropy | x86_shims_win32_ui.cpp:1551 | C |
| CoCreateInstance (ole32 via GPA) | PARTIAL | See the static table: .lnk shortcut does not exist (E_NOINTERFACE) | no | reading .lnk (0x41fc13, 0x41e45e) | — | C |
| CorExitProcess | — | NULL: optional for the CRT | yes (queried) | CRT exit | no shim (NULL) | C |
| GetLastActivePopup | — | NULL: optional for the CRT | no | CRT MessageBox | no shim (NULL) | C |
| GetProcessWindowStation | — | NULL: optional | no | CRT MessageBox | no shim (NULL) | C |
| GetUserObjectInformationA | — | NULL: optional | no | CRT MessageBox | no shim (NULL) | C |
| GetQueueStatus | — | NULL: optional | no | OpenSSL entropy | no shim (NULL) | C |
| DebugSetMute | — | NULL: without d3d9d.dll that is normal | yes (queried) | D3DX | no shim (NULL) | C |
| D3DXDoNotMute | — | NULL: normal | yes (queried) | D3DX | no shim (NULL) | C |
| StackWalk | — | NULL: dbghelp absent, normal (SymInitialize gives FALSE on purpose) | yes (queried) | stack dump | no shim (NULL) | C |
| CreateToolhelp32Snapshot and 10 more (Heap32*, Process32First, Thread32*, Module32*, CloseToolhelp32Snapshot) | — | NULL: optional | no | OpenSSL entropy | no shim (NULL) | C |
| NetStatisticsGet / NetApiBufferFree | — | NULL: optional | no | OpenSSL entropy | no shim (NULL) | C |
| RasDialA and 6 more (Ras*) | — | NULL: dial-up, queried at 0x10e58ea | yes (queried) | network (modem) | no shim (NULL) | C |
| TrackMouseEvent | STUB | TRUE without doing anything: WM_MOUSELEAVE (0x2a3) never arrives, so the game's handler 0x695450 does not run and the pointer state (highlight, edge scrolling) stays as if it were still inside the window | yes (0x694fbe, TME_LEAVE) | mouse: leaving the window | x86_shims_win32_wnd.cpp:769 | A |
| TryEnterCriticalSection | FAITHFUL | — | not seen | threads | x86_shims_kernel.cpp:868 | — |
| SymInitialize / SymSetOptions / SymCleanup | PARTIAL | SymInitialize gives FALSE on purpose (no symbols) | not seen | stack dump | — | C |

With their own shim but only requested by the embedded protection modules (C, not touched): `CompareFileTime`, `ConnectNamedPipe`/`CreateNamedPipeA`/`DisconnectNamedPipe`/`SetNamedPipeHandleState`, `CreateSemaphoreA`, `ReleaseSemaphore`, `CryptAcquireContextW`, `DuplicateHandle`, `FlushInstructionCache`, `GetAdaptersInfo`, `GetFileSizeEx`, `GetLogicalDrives`, `GetProcessAffinityMask`/`SetThreadAffinityMask`, `GetShortPathNameA`, `GetSystemDirectoryA`, `GetSystemTime`, `GetTempFileNameA` (always "tmp1.tmp"), `GetTokenInformation`, `IsValidSid`, `LoadLibraryExA/W`, `LocalLock`/`LocalUnlock`, `MoveFileExA`, `OpenFileMappingA/W`, `OpenProcess`, `RegCreateKeyA`, `RegDelete*`/`RegEnum*`/`RegQueryInfoKeyA` (stubs), `SHGetFolderPathA`, `SHGetSpecialFolderPathA`, `SetCurrentDirectoryA` (moves nothing), `SetFilePointerEx`, `SetFocus`, `SetForegroundWindow`. Note: it was not possible to tell for certain which ones SecuROM resolves at runtime (its VM leaves no sites in the coverage); the attribution comes from the sections where the strings are (`0x1b9…`-`0x1e6…`).


## 3. COM interfaces

| Interface | Class | What is missing | Runs? | Subsystem | Shim | Prio |
|---|---|---|---|---|---|---|
| IDirect3D9 / IDirect3DDevice9 / textures / surfaces / shaders / queries / states | FAITHFUL | Not evaluated here (another session) | yes | video | x86_shims_dx.cpp:1170, x86_d3d9_bridge.cpp | — |
| IDirect3DShaderValidator9 | FAITHFUL | Not evaluated here (another session) | yes | D3DX | x86_shims_dx.cpp:1526 | — |
| IDirectSound | PARTIAL | DuplicateSoundBuffer returns the same object without AddRef (two buffers share position and volume, and the first Release leaves the other dangling); limited QueryInterface; the hwnd is ignored; Initialize and Compact have no effect (fine) | yes | sound | x86_shims_dx.cpp:874 | B |
| IDirectSoundBuffer | PARTIAL | GetCaps only VOLUME|PAN|FREQUENCY (does not reflect PRIMARYBUFFER, 3D, LOCSOFTWARE, GETCURRENTPOSITION2); Restore DS_OK and there is never BUFFERLOST (correct on Mac); SetFormat accepts anything; IID_IKsPropertySet (EAX) and IID_IDirectSoundNotify give E_NOINTERFACE (valid: Windows without EAX does too) | yes | sound | x86_shims_dx.cpp:460 | B |
| IDirectSound3DBuffer | PARTIAL | Real position, distances and mode; SetVelocity and cones have no effect (not tested whether the game uses them) | not measured per method | 3D sound | x86_shims_dx.cpp:381 | B |
| IDirectSound3DListener | PARTIAL | SetDopplerFactor, SetAllParameters, GetAllParameters and the other getters return DS_OK without filling; QueryInterface writes NULL | not measured per method | 3D sound | x86_shims_dx.cpp:193-260 | B |
| IDxDiagProvider | FAITHFUL | Only accepts Initialize and GetRootContainer, as the game uses it | yes | video memory | x86_shims_dxdiag.cpp | — |
| IDxDiagContainer | PARTIAL | QueryInterface accepts any IID; the device GUID is compared with zeros (see IIDFromString) | yes | video memory | x86_shims_dxdiag.cpp | B |
| DirectDraw (via DirectDrawCreate) | FAITHFUL | Does not run; another game's own bridge | no | detection | x86_ddraw.cpp | — |
| DirectShow filters (IGraphBuilder, ISampleGrabber, NullRenderer; 0x10b5470, 0x10b62e8, 0x10b66a0) | STUB | CoCreateInstance gives E_NOINTERFACE; the game takes it as a missing codec | no | video (player or importer, unidentified) | x86_shims_dxdiag.cpp | B |
| IMalloc (SHGetMalloc) | STUB | Fake vtable: Alloc and Realloc return NULL | no | special folders | x86_shims_win32_ui.cpp:1343 | B |
| IShellLink / IPersistFile (via CoCreateInstance) | STUB | They do not exist | no | reading .lnk (Downloads folder) | — | C |

## 4. Fix batches, by source file

Parallelism rule: one agent per file. `win32_keyboard.*` (another branch) and `win32_vfs.cpp`, file mapping, cursor and volume (`shims-lote-s2`) stay out. They all start from integ-s2e + `shims-lote-s2` already integrated: that branch also touches `x86_shims_kernel.cpp` and `x86_shims_win32_wnd.cpp`, so **integrate it before opening batches K and W**. The new files avoid collisions: move the locale and time blocks out of `x86_shims_kernel.cpp`.

| Batch | File | What it fixes | Size | Prio | Depends on |
|---|---|---|---|---|---|
| **L1 Locale/language** | new `x86_shims_locale.cpp` (registered after all the others in `x86_hybrid.cpp`, so it wins without touching the old files; the old registrations are deleted in a final cleanup) | `EnumSystemLocalesA` (with `CallGuest`), `GetLocaleInfoA/W` per LCID, `IsValidLocale`, `IsValidCodePage`, `GetACP`/`GetCPInfo` (open with Esteban), `CompareStringA/W` (ICU/CoreFoundation), `GetStringTypeA/W`, `LCMapStringA/W`, `GetDateFormatA`, `GetTimeFormatA`, `MultiByteToWideChar`/`WideCharToMultiByte` (pages and short buffer) | large (16 functions, ~700 lines, tests with the CRT) | A | — |
| **L2 Time and dates** | new `x86_shims_time.cpp` (same method: registered last) | `FileTimeToSystemTime`, `SystemTimeToFileTime`, `FileTimeToLocalFileTime`, `LocalFileTimeToFileTime`, `SetFileTime`, `GetTimeZoneInformation`, `GetProcessTimes`; helps `GetFileInformationByHandle`/`FindFirstFile` with per-file dates | medium (7-9, ~250 lines) | A | `SetFileTime` and per-handle information need API from `win32_vfs.cpp` (request it from `shims-lote-s2`) |
| **K Core** | `x86_shims_kernel.cpp` | Per-thread `Fls*`/`Tls*` with a callback when the thread dies, real `GetFileType`, `FlushFileBuffers` (call the VFS), `ExitProcess` with all threads and the exit code, `InitializeCriticalSection*`, `GetSystemInfo`, `VirtualProtect`/`VirtualQuery`, `GetCurrentDirectory`/`SetCurrentDirectory`/`GetFullPathName`/`GetLongPathName`, `GetTempPath*`, `GetDiskFreeSpaceEx*` (statvfs), `GetDriveType`, `SetThreadPriority`/`GetThreadPriority`, `GetCommandLine*`, `GlobalMemoryStatus`, `FormatMessageA`, `IsBad*Ptr`, `GetEnvironment*`, file version (`GetFileVersionInfo*`/`VerQueryValueA`), `wsprintfA`, `SetThreadExecutionState` | large (~35; better split into K1 = Fls + GetFileType + Flush + exit, K2 = paths/disk, K3 = the rest) | A in K1, B in K2/K3 | shims-lote-s2 integrated; `FindFirstFile*`, attributes and share mode go in the VFS branch |
| **S Synchronization** | `x86_shims_sync.cpp` (+ `CloseHandle` in kernel.cpp: coordinate with K) | Object destruction with handle counting, `WAIT_ABANDONED`, real `PulseEvent`, `SetEvent`/`ResetEvent` with an invalid handle | medium (6-7, ~200 lines) | B | CloseHandle is edited by batch K; S only exposes the function |
| **W Window** | `x86_shims_win32_wnd.cpp` | `MoveWindow`/`SetWindowPos` with `WM_SIZE`/`WM_MOVE`, `DestroyWindow` with `WM_DESTROY`/`WM_NCDESTROY`, `DefWindowProcA`, `PeekMessageA` (`MSG.pt`, `MSG.time`), `GetWindowPlacement`, `IsIconic`/`IsZoomed`, `SetCapture`/`ReleaseCapture`, `GetAncestor`, `RegisterWindowMessageA`, `TrackMouseEvent` + `WM_MOUSELEAVE` from the host, `SetActiveWindow`, `ShowWindow` minimize, `GetClassInfoA`, `CreateWindowExA`, `GetDesktopWindow`, `SetCursorPos` | large (~18, ~450 lines) | A (MoveWindow, TrackMouseEvent), B | several are in `x86_shims_win32_ui.cpp` today: registering them here wins (wnd goes later) and U does not touch them. Careful: the cursor branch touches this file; do the capture and `SetCursorPos` last |
| **U Misc UI** | `x86_shims_win32_ui.cpp` | `SystemParametersInfoA` (wheel, special keys), `GetSystemMetrics`, real clipboard (NSPasteboard: `OpenClipboard`, `EmptyClipboard`, `Get/SetClipboardData`, `SetClipboardViewer`, format), `ShellExecuteA` (only http(s), with a log), `SHGet*` folders, `CreateDIBSection` and capture GDI (real size) or an honest failure, `SHGetMalloc`, `IIDFromString`/`StringFromGUID2` (with DxDiag), `Imm*` (decide with Esteban), AVI/IC (real AVI writer or documented failure), `VariantClear`/`VariantCopy` (together), `GetObjectA` | large (~45 if everything is done; U1 = SPI + metrics + clipboard + GUID ≈ 15 functions; U2 = GDI/AVI/IME/Shell) | A (SPI), B | U2 only if the function is requested; coordinate the GUID with DxDiag and `GetAdapterIdentifier` (D3D9 session) |
| **M Core misc** | `x86_shims_kernel_misc.cpp` | `SysReAllocString`, consistent `GetEnvironment*`, `GetDiskFreeSpaceA`, `SetFileTime` (if not in L2), real `FindFirstChangeNotification` with FSEvents (new file `x86_shims_fswatch.mm`) | small (5-6) | B | the folder watcher is a behavior change: test with Downloads |
| **D Audio/DxDiag** | `x86_shims_dx.cpp` (DirectSound area) and `x86_shims_dxdiag.cpp` | Own `DuplicateSoundBuffer`, `GetCaps`, listener `Get*`/Doppler, GUID | small (4-6) | B | `x86_shims_dx.cpp` is touched by the video session: agree on it or wait |

Recommended order: **K1 → L2 → L1 → W/U1 (in parallel) → S → K2/K3 → U2/M/D**. K1 and L2 have the most impact; L1 is the riskiest because it changes sorting, numbers and dates across the whole UI: compare it against the Windows or Aspyr reference before integrating.

Common traps: registering a name in two files means the last one wins (check `x86_hybrid.cpp:1157-1169`); the names in `IsLeafImport` (`x86_hybrid.cpp:717`) must remain leaves: `FlsGetValue`/`FlsSetValue` can stay if they only touch the TEB; a behavior change needs `ctest` tests and a live run with Esteban's permission.
