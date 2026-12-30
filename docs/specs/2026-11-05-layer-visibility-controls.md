# Layer visibility controls

## Purpose

Make layer visibility state easier to read and let an artist change all layers at once.

## Requested behaviour

- Each row eye is green when its layer is visible and red when hidden.
- One small Layers-panel button shows all layers if any are hidden; when all are visible, it hides all layers.
- Repeating the action reverses it.

## Approach

Use one compact eye button beside Clipping Mask. The alternative, separate Show All and Hide All buttons, takes more room and was not requested. Keep each row button as the control for its own layer.

## Implementation boundaries

- Bulk visibility is one Document operation. It changes the affected flags, marks the document modified, recomposites once, and emits one layer change.
- Use theme success/danger colours for green/red eye icons so they remain legible in light and dark themes.
- Do not add visibility animation, new persistence, or undo history for these view flags.
- Test all-visible, partial visibility, all-hidden, row eye colours, and the bulk toggle through the real QML UI.

## Status

Implemented in Draw1 v0.7.0 source. Manual theme contrast and narrow-window review remain open.
