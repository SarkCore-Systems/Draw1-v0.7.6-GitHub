# Fixed colours and brush reset — 13/11/2026

## Purpose
Add three fixed rows of common colours directly beneath Recent colours in the Colour panel. Clicking a swatch selects the drawing colour. Recent colours continue to behave as before. Keep the colour wheel, picker and hex field; allow the panel content to scroll if the available window height is too small. Use labelled, keyboard-operable swatches and preserve the existing offline preferences and artwork.

## Brush reset defect
Karl identified the reset of an individual brush and provided a screenshot: the confirmation and buttons are cut off at the right edge of the narrow Brushes panel. The shared confirmation currently assumes a fixed 300-pixel width with 240-pixel text, whereas a detached Brushes window is only 232 pixels wide. Constrain this confirmation to the brush panel width, align its right edge with the button, and wrap the text to the available space. Keep the existing confirmation, cancel and timeout semantics. Check both detached and docked panels; do not reset a user's actual settings during tests.

## Critique and checks
1. Fixed swatches should not replace or modify the recent-colour list merely by existing.
2. Six columns by three rows gives 18 compact, visible choices including neutrals and main hues; palette labels should identify them without relying on colour alone.
3. Colour-panel height must fit a small window, with scrolling to the lower rows. Retain panel placement, wheel, eyedropper and hex controls.
4. The reset warning must fit on narrow and detached windows and expose both actions without clipping; confirm/cancel and timeout still work.
5. Test clicks, recent-colour preservation, keyboard access, small-window scrolling, detached brush reset visibility and cancellation, then run the full regression. Verify a separate packaged Windows preview; physical use remains for Karl to test.

### Colour wheel interaction
The new scrollable panel caused the Flickable to take a mouse drag away from the colour wheel. Preserve the wheel's mouse grab for a drag that starts on it, while allowing the surrounding panel to scroll. Run the existing hue and saturation/brightness drag test plus the new palette tests. This is a regression fix required by the added scrolling.

## Windows preview installer
At Karl's request, package this tested development build as an installer EXE. Use a separately named per-user preview directory and Start menu entry, leaving existing Draw1 installations and file associations alone. Include the already bundled Qt and MSVC runtime DLLs. Do not automatically install over an existing preview directory. Provide an uninstaller that deletes only files listed from the bundle and removes directories only when empty; preserve unknown files and pictures. Do not claim isolated application settings unless implemented. Build an unsigned installer and clearly identify it as a v0.7.0 P1 preview, not v0.8.0.

For validation, use the same installer with a private no-registration switch and an explicitly named empty test directory. Compare the installed payload to the source by size and hash, launch the installed EXE with a disposable profile, and test uninstallation with an extra unknown file that must remain. Keep existing installed applications and active artwork untouched. Prior single-file portable extraction froze on this machine; do not claim this separate installer works unless its exact binary is exercised.
