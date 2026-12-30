"""Inspect PDFs produced by UiTest::paperPicturePresets (test dependencies: pypdf, Pillow)."""
import sys
from pathlib import Path

from pypdf import PdfReader


def verify(path, width_mm, height_mm, dpi):
    pages = PdfReader(path).pages
    assert len(pages) == 1
    page = pages[0]
    width_pt, height_pt = map(float, (page.mediabox.width, page.mediabox.height))
    assert abs(width_pt - width_mm * 72 / 25.4) <= 0.5
    assert abs(height_pt - height_mm * 72 / 25.4) <= 0.5
    width = round(width_mm * dpi / 25.4)
    height = round(height_mm * dpi / 25.4)
    samples = {}

    def inspect_tile(operator, args, matrix, text_matrix):
        if operator != b"Do":
            return
        name = str(args[0])[1:]
        image = next(item.image.convert("RGB") for item in page.images
                     if item.name.split(".")[0] == name)
        sx, _, _, sy, x, y = matrix
        assert abs(sx * dpi / 72 - image.width) < 0.001
        assert abs(sy * dpi / 72 - image.height) < 0.001
        left = round(x * dpi / 72)
        top = round((height_pt - y - sy) * dpi / 72)
        for px, py in [(width-3, height-3), (511,512), (512,512)]:
            if left <= px < left+image.width and top <= py < top+image.height:
                samples[px,py] = image.getpixel((px-left,py-top))

    page.extract_text(visitor_operand_before=inspect_tile)
    red, green, blue = samples[width-3,height-3]
    assert red == 255 and green < 120 and blue < 120
    for point in [(511,512), (512,512)]:
        assert samples[point] == (0,0,255)
    print(f"{path.name}: {width} x {height} px, native pitch, edge dot and tile seam verified")


if __name__ == "__main__":
    for paper, w, h in [("A3",297,420), ("A2",420,594)]:
        for dpi in (300,600,1200,2400):
            verify(Path(sys.argv[1]) / f"{paper}-{dpi}.pdf", w, h, dpi)
    verify(Path(sys.argv[1]) / "A3-horizontal-300.pdf", 420, 297, 300)
