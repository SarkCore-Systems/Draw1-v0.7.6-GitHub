# Straight ruler catch-area correction

12/11/2026. Karl confirmed the adjustable ruler works when a pen stroke starts directly on its line, but his first nearby stroke did not snap. The old catch distance is 16 screen pixels. Increase it to 32 screen pixels so the tolerance remains consistent when zooming. Stroke starts farther away continue as normal. Ruler geometry, brush pressure and artwork format are unchanged. Perspective snapping remains the fallback when the straight ruler does not catch the stroke.

Verify a stroke starting 25 screen pixels from the line is straight; verify a stroke starting more than 32 pixels away remains freehand. Run the UI and regression suite. Mouse-based automation is not proof of tablet behaviour; Karl must retest the packaged preview.

Karl asked for a wider catch area. Increase it to 64 screen pixels and test a start 50 pixels away, plus freehand behaviour at 90 pixels. This can capture more nearby strokes; tablet usability remains to be checked.
