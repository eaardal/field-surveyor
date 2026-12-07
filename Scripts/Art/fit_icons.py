"""Crops icon renders to their outline, pads them square and writes each size the game uses.

    python3 -I Scripts/Art/fit_icons.py DIR

Reads IC_<Name>.png from DIR and writes IC_<Name>_<size>.png beside it. Needs Pillow.
"""
import os
import sys

from PIL import Image

# The sizes the descriptors load (FSSurveyStationDescriptor.cpp, FSSurveyTabletDescriptor.cpp).
SIZES = {"IC_FSSurveyStation": (512, 256), "IC_FSSurveyTablet": (256, 64)}
MARGIN = 0.05  # of the side, left clear all round


def fit(image):
    box = image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    image = image.crop(box)
    side = int(max(image.size) / (1 - 2 * MARGIN))
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.paste(image, ((side - image.width) // 2, (side - image.height) // 2))
    return square


def main(folder):
    for name, sizes in SIZES.items():
        square = fit(Image.open(os.path.join(folder, name + ".png")).convert("RGBA"))
        for size in sizes:
            square.resize((size, size), Image.LANCZOS).save(os.path.join(folder, "%s_%d.png" % (name, size)))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "Saved/Art")
