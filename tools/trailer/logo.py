#!/usr/bin/env python3
"""The game's logo, drawn large for the trailer: python3 logo.py out.png"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
src = open(REPO + "/tools/gen_tex.py").read(); a = src.index("def logo():"); src = src[a:src.index("\nlogo()", a)]      # the function alone: the rest of that file writes every texture
FONT = REPO + "/assets/fonts/SairaStencilOne-Regular.ttf"
exec(src.replace("K = 6;", "K = 7;").replace(".resize((W, H), Image.LANCZOS)", "").replace('save("logo.rgba32", im)', "return im"))
logo().save(sys.argv[1])
