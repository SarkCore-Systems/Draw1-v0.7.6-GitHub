# Draw1 v0.7.6 instructions

Radial symmetry spokes are now bright blue and thicker. The unlocked centre pin also has a blue outline. Turn on **Radial** in the toolbar to see the spokes; the drawing behaviour is unchanged.


Use **New layer** in Layers to add a raster layer. Brush, Line, Box, Triangle and Oval paint on raster layers. Vector layer creation and path controls were removed from this v0.7.6 working build. When an older `.draw1` file contains vector layers, Draw1 converts them to pixels if the picture fits the conversion memory limit. Keep the original file and save a new copy after opening it.


Drag a panel edge to resize Brushes, Colour, Layers or Reference. Drag a panel or toolbar near a window edge or another panel to see its docking outline, then release to park it. Use **Settings → Reset workspace layout** to restore the default arrangement. On a wide window, Brushes and Reference start at the upper left, the puck sits beside Layers and Colour, and those panels sit on the right. Panels move inside the window when it becomes smaller. Library, Gallery, Settings, the grid controls and the quick wheel have a corner grip. In Colour, scroll to CMYK to mix the four percentages. The Reference ribbon button shows or hides its panel; choose **Open** inside it to load an image, and right-click the image to sample at the crosshair. Mesh (V) opens the transform controls. Choose Done to apply the mesh and resume painting. Saving a .draw1 document displays its pixel dimensions and DPI.

For A3 and A2, choose File → New picture, set the paper, DPI and **Picture layout** to Horizontal or Vertical, then select Start paper picture. The same Picture layout choice also controls standard pictures. In the paper window use Print… or Print PDF. Save editable marks as a .d1paper file.

## Start

1. Start `Draw1.exe`.
2. Create a canvas or open a `.draw1` image.
3. Choose a brush and colour, then draw.
4. Use Undo or Redo to reverse recent changes.
5. Save your work as `.draw1`.

## Window and toolbar controls

On Windows and macOS, use the controls after **Settings** to minimise, switch to **Dual screen mode**, or exit Draw1. Dual screen mode moves the Brushes, Colour and Layers panels to the other display, leaving the main display for the picture. Press the same button again to bring the panels back. The narrow strip along the top edge moves the app window; the 6 px window edges resize it. Drag the dotted grip to move the toolbar itself. Double-click the grip to turn the toolbar upright or flat.

If the picture has unsaved changes, closing Draw1 opens **Save**, **Discard** and **Cancel** choices. A new picture opens Save As when you choose Save. If saving fails or you cancel Save As, Draw1 stays open with your picture.

## Custom colour workspace

1. Open **Colour** and choose **Edit layout**. Drag the tools into the order you want and untick tools you want to hide.
2. Scroll to **Palettes**. Use **New palette** to save colours by hand or **From image** to make up to eight swatches from a PNG, JPEG, BMP or WebP image.
3. Press **Shift+C** while the pointer is over the drawing window. Pick a colour to close the wheel, or pin the wheel to keep it open. Drag the pinned wheel by its header.
4. Turn off **Custom colour workspace** in **Settings → General** to use the standard Colour panel. Turn it back on to restore your custom setup.

## Reference image

Use the toolbar **Reference** button to show or hide the reference panel. Choose **Open** inside the panel to select an image. **File → Open reference image…** also opens the chooser. Move the pointer over the reference and use the mouse wheel to zoom. Drag the image to pan. Choose **Fit** or double-click to see the full reference. Right-click any visible colour in the reference to select it for the brush. Hiding the panel keeps its image and zoom. The image stays out of the drawing and its saved file.

## Layers panel

Each layer row has an eye button. It is green when the layer is visible and red when the layer is hidden. Click it to change that layer. Use the small **Show/Hide all layers** eye button beside **Clipping Mask** to show every layer if any are hidden, or hide every layer if all are visible. Clicking it again reverses the action.

## Selection

Choose rectangle or lasso mode in the selection toolbar, then drag around the area to edit. Use **Select all**, **Invert** (`Ctrl+Alt+I`) or **Deselect** (`Ctrl+D`). Selection affects edits while active. The outline is not saved in the picture file.

## Clone Brush

1. Open **Brushes** and choose **Brush library…**.
2. Choose the **Clone** set, then select **Clone Brush**.
3. Hold **Alt** and click the picture to choose the sample point. A yellow marker shows the source.
4. Draw where you want the sampled pixels to appear. Mouse and pen input both work.
5. Open **Tip and feel** in the Brushes panel to adjust sample-all-layers, aligned source, edge clamping, marker visibility, scale and rotation.

Clone uses one fixed sample snapshot for each stroke. Undo reverses the whole stroke. A new document clears the source point. Very large canvases may refuse a clone stroke when its working memory would exceed the current safety limit.

## Scratch disk

Older pixel and mask undo steps can move to local scratch storage after undo use grows. Active canvas pixels remain in RAM. Scratch does not increase the maximum canvas size and is not a recovery file.

On Windows, open **Settings**, scroll to **Scratch disk**, and set one folder on C: plus a second folder on D:. Choose **Apply scratch folders**, then check the status reads **Ready**. Draw1 makes a private per-user subfolder and falls back between drives when space or access is unavailable. On macOS, Draw1 uses the per-user cache location; the folder can be changed in the same Settings section.

Scratch reads and writes run in the background. If scratch data cannot be verified, Undo leaves the picture and history unchanged and reports the problem. If both locations are full or unavailable, Draw1 keeps eligible undo data in RAM and may refuse later large operations under its existing memory limit. Draw1 removes the current scratch session on normal shutdown. Autosave remains separate crash recovery.

## OpenRaster import

Open a `.ora` file with **Open** or **Ctrl+O**. Draw1 reads it in the background and shows import progress. Press **Cancel** in the progress message to stop the import. If the current picture changes while the file is being read, Draw1 cancels the import and keeps the current picture. A successful import can be undone.

OpenRaster import is **Limited**. Unsupported blend modes may be mapped to Normal and reported as a warning. Groups and other unsupported features are not preserved. Save the imported layered picture as `.draw1` to keep editing it in Draw1. OpenRaster export remains **Planned**. Use PNG or JPG for a flattened export.

## Memory messages

Large canvases and undo history use substantial memory. If Draw1 refuses an operation, save your work and reduce the canvas size or undo history before trying again.

## Privacy

Artwork and preferences stay on this device. Draw1 has no account or telemetry requirement and works offline.
