"""The routes of a map from above, by height: python navview.py <map.nav> <out.png>. Red: a node that is not joined both ways to the rest."""
import struct, sys
from PIL import Image, ImageDraw
d = open(sys.argv[1], 'rb').read(); n = struct.unpack_from('<i', d, 4)[0]; P = [struct.unpack_from('<3f2i', d, 8 + 20 * i) for i in range(n)]; o = 8 + 20 * n; L = [struct.unpack_from('<49i', d, o + 196 * i) for i in range(n)]; G = [set(l[1:1 + l[0]]) for l in L]; B = [set() for _ in G]
for i, g in enumerate(G):
    for j in g: B[j].add(i)
def reach(g, s):
    seen, q = {s}, [s]
    while q:
        for j in g[q.pop()]:
            if j not in seen: seen.add(j); q.append(j)
    return seen
main = max((reach(G, i) & reach(B, i) for i in range(1, n, 23)), key=len); print(n, 'nodes', len(main), 'joined')
LEV = [(-999, -60), (-60, 90), (90, 240), (240, 999)]; S = 760; im = Image.new('RGB', (S * 2, S * 2), (16, 18, 22)); dr = ImageDraw.Draw(im); R = 1080
for k, (a, b) in enumerate(LEV):
    ox, oy = k % 2 * S, k // 2 * S; T = lambda p: (ox + (p[0] + R) / 2 / R * S, oy + (R - p[1]) / 2 / R * S); dr.rectangle((ox, oy, ox + S - 1, oy + S - 1), outline=(80, 80, 90)); dr.text((ox + 6, oy + 4), 'z %d .. %d' % (a, b), fill=(255, 255, 160))
    for i, p in enumerate(P):
        for j in G[i]:
            if a <= p[2] < b or a <= P[j][2] < b: dr.line((T(p), T(P[j])), fill=(70, 90, 120) if a <= p[2] < b and a <= P[j][2] < b else (110, 90, 40))
    for i, p in enumerate(P):
        if a <= p[2] < b: x, y = T(p); dr.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(90, 230, 110) if i in main else (255, 60, 50))
im.save(sys.argv[2])
