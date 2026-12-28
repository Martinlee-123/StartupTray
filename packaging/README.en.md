# StartupTray 0.9.13 RC 2

The portable build includes Try-Demo.cmd for isolated samples and Open-Manager.cmd for the real dashboard. Exit the previous version via its tray menu before opening the real dashboard. Check the window title for RC 2. The sidebar offers Simple and Pro views. Select totals to filter the four-column app grid. In smaller windows use the top toolbar and the overflow menu. The view choice is stored in layout-v1.dat for the current user. Demo choices reset on exit.

Windows 10 and 11 x64. This unsigned preview checks GitHub only on request. Open Start.html for the illustrated offline guide in Chinese and English. The program uses Simplified Chinese, Traditional Chinese and English.

## Try RC 2

Open Notifications and select Scan and backup for per-source status, item counts, unknown states and Windows error codes. A dash after a failed read means the count is unknown. Press F5 to retry failed watches without resetting active ones. The hidden panel releases its image, icons and metadata caches after about 20 seconds.

Update checks cover release candidates and stable releases. Beta 10 uses a separate manifest. Download RC 2 manually for the first upgrade, exit the previous version and review any delayed launches before switching.

- Press Ctrl+F to combine search terms. Try wx for 微信 or wct for WeChat. Pinyin initials cover common simplified Chinese characters. Use the original name for rare characters or alternate pronunciations.
- Select Preview minimal on the overview to review a lean startup. Custom starts with every switch set to Keep. Choices are saved separately for four profiles. Select Apply and confirm to change any startup switches.
- Notifications groups new apps, re-enabled events, scan warnings and the latest session update result. Open it from the sidebar or overflow menu. Leaving Settings no longer loses an update result.
- In Health, sample processes and sort by cumulative CPU time or working set. Unmatched apps appear last. Choose Health to restore diagnostic priority. These values cannot establish boot duration.
- A partial scan reports how many of five startup sources were fully read. Click for details. Quick panel metadata loads in the background on a cache miss. After a six-second timeout, select Retry or press F5.

## Settings and diagnostics

At the bottom of Settings, Export saves a .stcfg file with language, appearance, launch view, density, layout, alerts, pins and groups. This file includes app names and custom labels in plaintext. Keep it private. Import checks the file before asking to replace these settings. Apps match by source and entry name. Importing never installs missing apps.

Reset defaults applies to the same settings. Startup switch states, hotkeys, launch delays and startup history are preserved. Pin and category undo records from this session are cleared. A single backup is written to %LOCALAPPDATA%\StartupTray\before-import.stcfg before importing or resetting. Import that file to restore it. In the demo, file transfers are disabled and Reset changes only samples.

Right-click an app for recommendations, pinning, location or file properties. File actions require a verified local EXE. If Windows denies access to a source, check Settings > Apps > Startup and use F5 to retry.

Version and updates asks before contacting api.github.com for the latest stable release and raw.githubusercontent.com for downloads/candidate.txt. Requests include an app version and normal connection metadata. No inventory or logs are sent. Demo mode stays offline. Browser navigation requires confirmation. A separate prompt offers a download from the repository and checks SHA-256 and both Authenticode signatures. Windows may contact certificate services. Both files must share a trusted signing certificate. RC 2 is unsigned and cannot launch an update. Only an installed, signed version with a matching newer MSI and a second confirmation can start Windows Installer.

The quick panel rescans startup states each time it opens. On first open it reads pinned app details in the background. Use F5 to refresh names and icons. The hidden panel keeps up to eight app icons and drops its saved frame after about 20 seconds.

In a normal session, unhandled Windows exceptions can produce a local %LOCALAPPDATA%\StartupTray\crash-v1.log entry with a UTC timestamp, version and exception code. The log excludes paths, commands and dumps. It stays on this computer and starts over when it reaches 16 KiB. Force quits or power loss may leave no record. Exit StartupTray before deleting it. Demo sessions do not enable crash logging.

## First-run tour

The six-step tour opens in the manager. Click the dashed box or Next to advance without activating the highlighted control. Left and Right change steps. Finish, Skip or Esc dismisses the tour. Press F1 or choose Guided tour in Guide to replay it. A normal session saves completion for this Windows account. Demo mode always starts fresh. Silent sign-in startup does not open the tour.

## Start here

1. Extract the portable archive to a fixed folder. Try-Demo.cmd runs the 16 sample apps in memory. Check the window says Demo. The demo uses no real startup entries or global hotkeys, launches no delayed targets and discards all changes on exit.
2. Launch StartupTray.exe to manage real entries. The alternative MSI installs for the current account in %LOCALAPPDATA%\Programs\StartupTray and adds one Start menu shortcut. Installation does not enable sign-in startup.
3. Click the tray icon to open the pinned list. Open Manager for the four-column dashboard. Expand groups, move cards, click pins or inspect app details. Switch changes affect subsequent sign-ins. Close hides the window when the tray is available. Right-click the tray icon and choose Exit to quit.

## Changes in this build

- Ctrl+L opens the last 250 observed changes. The initial scan is silent. Later scans can compare against the prior session. Unread indicators reset on exit. An observation cannot identify the actor or exact time. The app cannot detect temporary changes between scans. Turning off alerts stops listening but later refreshes can still record differences.
- Save a snapshot before editing. Restore previews eligible differences for up to 100 personal switches. If a batch fails, verified changes are reversed in reverse order where possible. A conflict, unreadable data or an uncertain write may require manual review. Ctrl+H shows the last 100 operations performed by StartupTray. Restore does not recreate missing programs or commands.
- Ctrl+T opens Toolbox. Profiles exclude system, security, unfamiliar, unavailable and delayed entries. Health groups matching paths and offers local signature checks without an online revocation lookup. Classification does not establish trust. Sampling aggregates readable same-session processes by full path. CPU time and working set are not measurements of boot duration. Repeat after 250 ms or more to estimate the CPU percentage for unchanged process groups. Sign-in mode takes a single sample after about one minute.
- Ctrl+comma opens appearance, language, global shortcut and alert settings. The new settings reader accepts three-field 0.9.4 settings and saves six fields. Back up your local folder before switching versions. A bad file can be retained and recovered from the last good settings copy. The earlier candidate built outside Windows may use different file formats.

## Delay and uninstall

Only an explicitly enabled personal StartupTray login shortcut can arm 30, 60 or 120 second delays. Delaying a personal, argument-free GUI app turns its original switch off. An updated target, a conflicting running process, a changed plan, exiting the tray or exceeding the deadline by more than 30 seconds may skip that launch. The original switch remains off.

Before moving the app, upgrading or uninstalling it, cancel every delay and restore the corresponding switch. Review conflicts individually. Remove the StartupTray sign-in shortcut if you added it. Exit from the tray. Uninstall an installed copy through Windows Settings, or delete the extracted folder for a portable copy. Prior copies must be closed before an upgrade. This MSI detects older packages in the same upgrade family and blocks downgrades. Verify upgrades on a test account before deployment. The MSI does not reverse previous switch changes or erase your local history.

## Privacy and coverage

The program reads supported Run keys, Startup folders and StartupApproved states. It does not manage services, scheduled tasks, RunOnce or packaged-app startup tasks. With user confirmation it can create a personal startup shortcut or modify recognized approval states. Machine-wide changes require administrator consent. The approval format may differ between Windows versions.

Preferences and pins remain in %LOCALAPPDATA%\StartupTray. History, activity, snapshots and delay plans are encrypted for the current user with DPAPI. Paths and arguments are checked with digests. Resource samples remain in memory. No telemetry, cloud sync, automatic downloads or unattended updates. Other applications may have their own network behavior. Do not share your private data files.
