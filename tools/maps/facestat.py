"""Which textures make the faces and the texinfos of a .bsp: python facestat.py <map.bsp>"""
import collections, struct, sys
d = open(sys.argv[1], 'rb').read(); L = [struct.unpack_from('<ii', d, 8 + 8 * i) for i in range(19)]; T = [d[L[5][0] + i + 40:L[5][0] + i + 72].split(b'\0')[0].decode('latin-1') for i in range(0, L[5][1], 76)]
F, I = collections.Counter(), collections.Counter(T)
for i in range(0, L[6][1], 20): F[T[struct.unpack_from('<h', d, L[6][0] + i + 10)[0]] if struct.unpack_from('<h', d, L[6][0] + i + 10)[0] < len(T) else '?'] += 1
for t, n in F.most_common(28): print('%-44s faces %5d  texinfo %5d' % (ascii(t), n, I[t]))
