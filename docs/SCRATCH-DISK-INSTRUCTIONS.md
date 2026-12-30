# Scratch disk instructions

## Status

Available in the v0.7.0 test candidate for pixel and mask undo records. Active canvas pixels, masks, composite and GPU resources remain in RAM. Scratch does not increase the maximum canvas size and is not an autosave or recovery copy.

## Windows

Draw1 uses a private per-user folder on C: and, when available, a second private per-user folder on D:. It chooses a location with enough free space for each new undo payload. If one drive is unavailable or too full, Draw1 tries the other.

To change the folders:

1. Open **Settings**.
2. Scroll to **Scratch disk**.
3. Enter one or two folders. Use one folder on C: and one on D: for the recommended setup.
4. Select **Apply scratch folders**.
5. Check that the status says **Ready**.

Draw1 creates a SarkCore Systems/Draw1 subfolder and limits access to the current user. Do not manually edit or move files inside a Draw1 session folder.

## macOS

Draw1 uses a private folder under the current user's cache location. Use **Settings > Scratch disk** to select another folder if needed. Windows drive-letter fields are not shown on macOS.

## Undo and scratch cleanup

When resident undo data grows beyond its threshold, Draw1 can write eligible older pixel or mask changes to scratch in a background worker. Undo/Redo reads and verifies the data before changing the picture. A failed read leaves the picture and history position unchanged.

Scratch data is temporary. Draw1 removes the current session's files on normal shutdown. A crash may leave an unused session folder; do not delete a folder while Draw1 is running. Autosave remains the separate crash recovery path.

If both folders are unavailable, full, or past the configured quota, Draw1 keeps the undo data in RAM and shows a status message. Some operations can still be refused by the existing RAM safety limits.


## Windows default and optional second volume (P1 candidate)

Draw1's default scratch folder comes from Qt's per-user cache location. To add an optional second scratch volume, set `DRAW1_SCRATCH_ROOT` before launching Draw1, or choose the second folder in Draw1's scratch settings. The selected folder is validated before use. Do not point it at a drive root or a folder containing artwork you want to manage manually. Scratch data is temporary undo support, not an artwork backup.
