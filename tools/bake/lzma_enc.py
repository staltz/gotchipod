#!/usr/bin/env python3
import lzma
import sys

src, dst, lc, lp, pb = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
data = open(src, 'rb').read()
filters = [{
    'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME,
    'dict_size': max(1 << 16, 1 << (len(data) - 1).bit_length()),
    'lc': lc, 'lp': lp, 'pb': pb, 'nice_len': 273, 'mf': lzma.MF_BT4, 'depth': 0,
}]
open(dst, 'wb').write(lzma.compress(data, format=lzma.FORMAT_RAW, filters=filters))
