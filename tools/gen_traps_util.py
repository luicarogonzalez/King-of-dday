"""What the makers of models of the traps share."""
import os
import numpy as np
from PIL import Image
import gen_moneybag as g

OBJ = os.path.join(g.HERE, '..', 'models', 'objects')
DARK = 0.5              # the engine multiplies the skins by 2 (cvar intensity): here the colors are the ones of the screen
rng = np.random.default_rng(1944)


def noise(h, w, base, a=10):
    soft = np.asarray(Image.fromarray((rng.random((8, 8)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), float) / 255 - .5
    return Image.fromarray(np.clip(np.array(base, float)[None, None] + (rng.normal(0, 1, (h, w)) * a * .4 + soft * a * 3)[..., None], 0, 255).astype(np.uint8))
