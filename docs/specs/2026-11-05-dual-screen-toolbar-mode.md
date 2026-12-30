# Dual screen toolbar mode

## Purpose

Make the existing two-display workspace available from the toolbar while freeing the former Maximise/Restore position for the requested Dual screen mode control.

## Requested behaviour

- Replace the toolbar's Maximise/Restore control with a **Dual** screen button.
- Entering mode moves Brushes, Colour and Layers to the other connected display and maximises the main canvas window.
- The same button exits the mode, docks the panels back, and restores the main window to its prior maximised or windowed state.
- Move the all-layers visibility button directly beside **Clipping Mask**.

## Approach

Reuse `useTwoScreens()`, `spreadPanels()` and `gatherPanels()` rather than add another monitor-placement implementation. The competing approach, stretching the main window across every monitor, remains available in Settings but is a different workspace.

## Boundaries and failure handling

- With only one connected display, keep the current workspace and use the existing explanatory message.
- The toolbar mode state follows panel movement initiated from Settings as well as from the toolbar.
- Do not remove the existing full-screen shortcut or frameless window edge resizing.
- Keep layer visibility changes in one Document batch so the composite is updated once.

## Verification

UI tests cover the replacement button, toggle state, panel return, main window state, layer-button location, and show/hide behaviour. Physical Windows and macOS two-display checks remain separate release gates.
