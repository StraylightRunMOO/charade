#!/usr/bin/env python3
"""Independent Python wire decoder for the published demo captures.
Not a complete protocol validator: checks independent framing, field offsets,
resource data, frame sequencing, RLE and final grid against known values.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent / 'protocol-vectors'

def binary(data):
    at = 0
    while at < len(data):
        op, size = struct.unpack_from('<BH', data, at)
        at += 3
        assert size <= 4096 and at + size <= len(data)
        yield op, data[at:at+size]
        at += size
    assert at == len(data)

def dcs(data):
    at = 0
    while at < len(data):
        if data.startswith(b'\x1bP>777;1~', at):
            end = data.index(b'\x1b\\', at)
            raw = bytes.fromhex(data[at+9:end].decode('ascii'))
            records = list(binary(raw))
            assert len(records) == 1
            yield records[0]
            at = end + 2
        else:
            m = re.match(rb'\x1b\[>777;([12]);([1-9][0-9]{0,9})~', data[at:])
            assert m is not None
            yield 7 if m[1] == b'1' else 8, struct.pack('<I', int(m[2]))
            at += len(m[0])

def verify(records):
    grid = None
    styles, paints, glyphs = [], [], []
    seq, epoch = 0, 0
    for op, p in records:
        if op == 1:
            ep, sn, w, h = struct.unpack('<IIHH', p)
            assert sn == seq+1 and ep in (epoch, epoch+1)
            if ep != epoch:
                grid = [None] * (w*h)
                styles, paints, glyphs = [], [], []
            epoch = ep
        elif op in (2, 3, 4):
            target = {2:styles, 3:glyphs, 4:paints}[op]
            assert struct.unpack_from('<H', p)[0] == len(target)
            target.append(p[2:])
        elif op == 5:
            x,y,count,repeat = struct.unpack_from('<HHHB',p)
            if repeat == 2:
                style, = struct.unpack_from('<H', p, 7)
                assert len(p) == 9+count and all(32 <= c <= 126 for c in p[9:])
                tokens = [(c,style,1,0) for c in p[9:]]
            else:
                assert repeat in (0,1)
                tokens = list(struct.iter_unpack('<IHBB',p[7:]))
                assert len(tokens) == (1 if repeat else count)
                if repeat: tokens *= count
            assert x+count <= w and y<h
            grid[y*w+x:y*w+x+count] = tokens
        elif op == 9:
            x,y,ww,hh,g,style,width,flags = struct.unpack('<HHHHIHBB',p)
            assert ww and hh and x+ww <= w and y+hh <= h and width==1 and flags==0
            for j in range(y,y+hh):
                grid[j*w+x:j*w+x+ww]=[(g,style,width,flags)]*ww
        elif op == 6:
            assert struct.unpack('<HHBB',p) == (0,0,0,0)
        elif op == 7:
            assert struct.unpack('<I',p)[0] == sn
            assert None not in grid
            seq = sn
        else:
            raise AssertionError(op)
    assert (w,h,epoch,seq) == (40,6,1,2)
    assert len(styles)==2 and len(paints)==1 and len(glyphs)==1
    assert styles[1][:5] == bytes((3,0,160,220,255))
    assert struct.unpack_from('<H',styles[1],17)[0] == 0
    assert styles[1][31:37] == bytes((24,2,167,139,250,192))
    assert struct.unpack_from('<I',styles[1],37)[0] == 1800
    assert paints[0][:3] == bytes((1,1,3))
    assert struct.unpack_from('<HHHH',paints[0],5) == (2,1,15,1)
    assert glyphs[0] == b'\x01\x03e\xcc\x81'
    expected = [(32,0,1,0)]*(w*h)
    for x,c in enumerate('ENCHANTED SWORD',2): expected[w+x]=(ord(c),1,1,0)
    expected[3*w+2]=(ord('界'),0,2,0)
    expected[3*w+3]=(0,0,0,1)
    expected[3*w+5]=(0x80000000,0,1,0)
    for x,c in enumerate('HP: 99',2): expected[4*w+x]=(ord(c),0,1,0)
    assert grid==expected
    return grid

if __name__ == '__main__':
    folder = pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else ROOT
    b = list(binary((folder/'demo.bin').read_bytes()))
    d = list(dcs((folder/'demo.dcs').read_bytes()))
    assert b==d
    assert verify(b)==verify(d)
    print(f'Independent decoder: {len(b)} records, 2 frames, all 240 final cells and rich resources match')
