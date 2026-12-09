# SessionConnected brightness bootstrap

Store-only packaged Win32 COM background task for Windows 10 version 2004 and later.

- `--register`: idempotently registers `SystemTriggerType.SessionConnected`.
- `--unregister`: removes the registration by its stable task name.
- `--status`: exits `0` when registered and `2` when absent.
- `--background-task-server`: COM activation mode declared by the MSIX manifest.

The process restores configured SDR brightness and exits. It does not host the tray application.
