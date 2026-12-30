"""8bpp TIM files"""
import struct
import numpy as np
def tim8(im, x, y, py, whole=None):
    """whole: the picture that im is a part of, when its parts share a palette"""
    a = np.asarray(im); c = a[..., :3].astype(int) // 8; v = c[..., 0] | c[..., 1] << 5 | c[..., 2] << 10 | 0x8000; v[a[..., 3] < 128] = 0
    w = v
    if whole is not None: b = np.asarray(whole); w = (b[..., 0].astype(int) // 8 | b[..., 1].astype(int) // 8 << 5 | b[..., 2].astype(int) // 8 << 10 | 0x8000)[b[..., 3] >= 128]
    u = [0] + [k for k in np.unique(w) if k]; assert len(u) <= 256
    p = np.searchsorted(np.array(u), v).astype(np.uint8)
    return struct.pack('<IIIHHHH256H', 0x10, 9, 524, 0, py, 256, 1, *(u + [0] * (256 - len(u)))) + struct.pack('<IHHHH', 12 + p.size, x, y, im.width // 2, im.height) + p.tobytes()
